/*
 * Multiplayer mode on the map (3ds_overworld_link.h): each player shares
 * where they are (struct PresenceState, through 3ds_net_presence.h), and the
 * others are shown as object events of the port's own: the rival's Brendan
 * or May sprites (the player's own would take the player's palette slot),
 * spawned and walked the way the follower is (follower_mon.c).
 *
 * Not the link rooms' way (overworld.c, SpawnLinkPlayers): those run every
 * player in lockstep from the keys sent each frame, which only works with
 * everyone in one small room. Here each game runs alone and the others
 * replay the steps they were told about: a step is shared when it starts,
 * its destination tile then taken (the avatars are solid, as people are),
 * and the last few tiles go along, so a step missed in between is still
 * walked.
 */
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "constants/characters.h"
#include "3ds_field_view.h"
#include "3ds_log.h"
#include "3ds_net_presence.h"
#include "3ds_overworld_link.h"
#include "event_object_movement.h"
#include "field_effect.h"
#include "field_effect_helpers.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "local_link.h"
#include "main.h"
#include "overworld.h"
#include "script.h"
#include "sprite.h"
#include "constants/event_object_movement.h"
#include "constants/event_objects.h"
#include "constants/field_effects.h"

#define STATE_VERSION 2     /* 2: name and trainer id */
#define TRAIL 4             /* tiles before the latest that go along */
#define REMOTE_MAX NET_PRESENCE_MAX_PEERS
/* Local ids no map's people use (the most a map has is 46): removing one
 * by id sets its template's flag, and there is none. 254 is the follower's,
 * 236-240 the Berry Blender's. */
#define LOCALID_REMOTE_FIRST 250
#define QUEUE 8
#define KEEPALIVE_FRAMES 30 /* shared again this often while nothing changes */
#define VIEW_MARGIN 1       /* inside the window objects are let go outside */
#define IDLE_FRAMES 6       /* no step this long after the last: it stopped */

enum { SPEED_SLOW, SPEED_NORMAL, SPEED_FAST, SPEED_FASTER };
enum
{
    PF_FEMALE = 1 << 0,
    PF_HIDDEN = 1 << 1, /* the player isn't seen (through a door...) */
    PF_COOP = 1 << 2,   /* waiting for a partner in a trainer battle (3ds_coop_battle.h) */
};

/* What each player shares. Both ends are the same build (3ds_local.c links
 * only those), so the layout is the same. */
struct PresenceState
{
    u8 version, flags, mapGroup, mapNum;
    s16 x, y;            /* map-local: the tile the latest step goes to */
    u8 elevation, facing, avatarState, speed;
    u16 step;            /* steps taken (wraps) */
    u8 warp;             /* changes on a jump that isn't a step: a warp, flying... */
    u8 pad;
    s16 trail[TRAIL][2]; /* the tiles of steps step-1, step-2... in this map */
    u8 name[PLAYER_NAME_LENGTH + 1];
    u16 trainerId;       /* the public one, as the wireless link shows it */
};

struct QueuedStep
{
    s16 x, y;
    u8 speed;
};

/* Another player. */
struct Remote
{
    bool8 used;
    u16 peer;
    u16 step;
    u8 warp;
    bool8 placed;  /* step and warp say where its avatar is */
    u8 graphicsId;
    u8 blob;       /* its surf blob's sprite, MAX_SPRITES for none */
    u8 queued;
    u8 idleFrames; /* since its last step ended, up to IDLE_FRAMES */
    struct QueuedStep queue[QUEUE];
    struct PresenceState st;
};

static struct
{
    bool8 valid;
    bool8 shifted;   /* the camera crossed into a connected map this frame */
    u8 mapGroup, mapNum;
    s16 x, y;        /* object coordinates (MAP_OFFSET in) */
    u16 step;
    u8 warp;
    s16 trail[TRAIL][2];
    struct PresenceState last;
    u16 sinceSent;
} sMe;

static struct Remote sRemotes[REMOTE_MAX];

bool8 OverworldLink_IsRemote(const struct ObjectEvent *objectEvent)
{
    return objectEvent->active && objectEvent->localId >= LOCALID_REMOTE_FIRST
        && objectEvent->localId < LOCALID_REMOTE_FIRST + REMOTE_MAX;
}

static struct ObjectEvent *FindAvatar(u32 slot);

u16 OverworldLink_PeerOf(const struct ObjectEvent *objectEvent)
{
    u32 slot;

    if (!OverworldLink_IsRemote(objectEvent))
        return 0;
    slot = objectEvent->localId - LOCALID_REMOTE_FIRST;
    return sRemotes[slot].used && sRemotes[slot].st.version == STATE_VERSION ? sRemotes[slot].peer : 0;
}

bool8 OverworldLink_PeerInfo(u16 peer, u8 *name, u16 *trainerId)
{
    u32 i;

    for (i = 0; i < REMOTE_MAX; i++)
    {
        if (sRemotes[i].used && sRemotes[i].peer == peer && sRemotes[i].st.version == STATE_VERSION)
        {
            if (name != NULL)
            {
                memcpy(name, sRemotes[i].st.name, PLAYER_NAME_LENGTH + 1);
                name[PLAYER_NAME_LENGTH] = EOS;
            }
            if (trainerId != NULL)
                *trainerId = sRemotes[i].st.trainerId;
            return TRUE;
        }
    }
    return FALSE;
}

/* That player waits for someone to join their trainer battle. */
bool8 OverworldLink_PeerCoopWaiting(u16 peer)
{
    u32 i;

    for (i = 0; i < REMOTE_MAX; i++)
        if (sRemotes[i].used && sRemotes[i].peer == peer && sRemotes[i].st.version == STATE_VERSION)
            return (sRemotes[i].st.flags & PF_COOP) != 0;
    return FALSE;
}

/* The avatar of a player, for the other one to be turned to. */
struct ObjectEvent *OverworldLink_AvatarOf(u16 peer)
{
    u32 i;

    for (i = 0; i < REMOTE_MAX; i++)
        if (sRemotes[i].used && sRemotes[i].peer == peer)
            return FindAvatar(i);
    return NULL;
}

static struct ObjectEvent *FindAvatar(u32 slot)
{
    u32 i;

    for (i = 0; i < OBJECT_EVENTS_COUNT; i++)
        if (gObjectEvents[i].active && gObjectEvents[i].localId == LOCALID_REMOTE_FIRST + slot)
            return &gObjectEvents[i];
    return NULL;
}

void OverworldLink_CameraShift(s16 dx, s16 dy)
{
    u32 i, j;

    if (sMe.valid)
    {
        sMe.x -= dx;
        sMe.y -= dy;
        for (i = 0; i < TRAIL; i++)
        {
            sMe.trail[i][0] -= dx;
            sMe.trail[i][1] -= dy;
        }
        sMe.shifted = TRUE;
    }
    for (i = 0; i < REMOTE_MAX; i++)
        for (j = 0; j < sRemotes[i].queued; j++)
        {
            sRemotes[i].queue[j].x -= dx;
            sRemotes[i].queue[j].y -= dy;
        }
}

/* ---- What we share -------------------------------------------------------- */

static u8 AvatarState(void)
{
    if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_MACH_BIKE))
        return PLAYER_AVATAR_STATE_MACH_BIKE;
    if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_ACRO_BIKE))
        return PLAYER_AVATAR_STATE_ACRO_BIKE;
    if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_SURFING))
        return PLAYER_AVATAR_STATE_SURFING;
    if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_UNDERWATER))
        return PLAYER_AVATAR_STATE_UNDERWATER;
    return PLAYER_AVATAR_STATE_NORMAL;
}

/* The pace of the player's step, from its movement action (as follower_mon.c). */
static u8 PlayerSpeed(const struct ObjectEvent *player)
{
    u8 action = player->movementActionId;
    u8 dir = player->movementDirection;

    if (action == GetWalkSlowMovementAction(dir))
        return SPEED_SLOW;
    if (action == GetWalkFastMovementAction(dir) || action == GetPlayerRunMovementAction(dir)
     || action == GetRideWaterCurrentMovementAction(dir))
        return SPEED_FAST;
    if (action == GetWalkFasterMovementAction(dir))
        return SPEED_FASTER;
    return SPEED_NORMAL;
}

static void Publish(void)
{
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];
    struct PresenceState st;
    s16 x = player->currentCoords.x, y = player->currentCoords.y;
    u8 group = gSaveBlock1Ptr->location.mapGroup, num = gSaveBlock1Ptr->location.mapNum;
    u32 i;

    if (!sMe.valid)
    {
        memset(&sMe, 0, sizeof(sMe));
        sMe.valid = TRUE;
        sMe.mapGroup = group;
        sMe.mapNum = num;
        sMe.x = x;
        sMe.y = y;
    }
    else if ((group != sMe.mapGroup || num != sMe.mapNum) && !sMe.shifted)
    {
        /* Another map, not by walking into it. */
        sMe.warp++;
        sMe.x = x;
        sMe.y = y;
    }
    else if (x != sMe.x || y != sMe.y)
    {
        if (abs(x - sMe.x) + abs(y - sMe.y) <= 2)
        {
            /* A step (two tiles: a ledge). */
            memmove(&sMe.trail[1], &sMe.trail[0], sizeof(sMe.trail[0]) * (TRAIL - 1));
            sMe.trail[0][0] = sMe.x;
            sMe.trail[0][1] = sMe.y;
            sMe.step++;
        }
        else
        {
            sMe.warp++;
        }
        sMe.x = x;
        sMe.y = y;
    }
    sMe.mapGroup = group;
    sMe.mapNum = num;
    sMe.shifted = FALSE;

    memset(&st, 0, sizeof(st));
    st.version = STATE_VERSION;
    st.flags = (gSaveBlock2Ptr->playerGender == FEMALE ? PF_FEMALE : 0) | (player->invisible ? PF_HIDDEN : 0)
             | (OverworldActivity_CoopWaiting() ? PF_COOP : 0);
    st.mapGroup = group;
    st.mapNum = num;
    st.x = x - MAP_OFFSET;
    st.y = y - MAP_OFFSET;
    st.elevation = player->currentElevation;
    st.facing = player->facingDirection;
    st.avatarState = AvatarState();
    st.speed = PlayerSpeed(player);
    st.step = sMe.step;
    st.warp = sMe.warp;
    memcpy(st.name, gSaveBlock2Ptr->playerName, sizeof(st.name));
    st.trainerId = gSaveBlock2Ptr->playerTrainerId[0] | (gSaveBlock2Ptr->playerTrainerId[1] << 8);
    for (i = 0; i < TRAIL; i++)
    {
        st.trail[i][0] = sMe.trail[i][0] - MAP_OFFSET;
        st.trail[i][1] = sMe.trail[i][1] - MAP_OFFSET;
    }
    /* The pace only matters as a step starts: kept from changing alone. */
    if (st.step == sMe.last.step && st.warp == sMe.last.warp)
        st.speed = sMe.last.speed;
    if (memcmp(&st, &sMe.last, sizeof(st)) != 0 || ++sMe.sinceSent >= KEEPALIVE_FRAMES)
    {
        sMe.last = st;
        sMe.sinceSent = 0;
        NetPresence_Publish(&st, sizeof(st));
    }
}

/* ---- The others ----------------------------------------------------------- */

/* Where a map's tile (0, 0) is in ours: the same map, or one connected to it
 * (as fieldmap.c, AddCameraConnections, places them). */
static bool8 MapOrigin(u8 group, u8 num, s16 *ox, s16 *oy)
{
    const struct MapConnections *connections = gMapHeader.connections;
    s32 i;

    if (group == gSaveBlock1Ptr->location.mapGroup && num == gSaveBlock1Ptr->location.mapNum)
    {
        *ox = *oy = 0;
        return TRUE;
    }
    if (connections == NULL)
        return FALSE;
    for (i = 0; i < connections->count; i++)
    {
        const struct MapConnection *c = &connections->connections[i];
        const struct MapHeader *other;

        if (c->mapGroup != group || c->mapNum != num)
            continue;
        other = Overworld_GetMapHeaderByGroupAndId(group, num);
        switch (c->direction)
        {
        case CONNECTION_NORTH:
            *ox = c->offset;
            *oy = -other->mapLayout->height;
            return TRUE;
        case CONNECTION_SOUTH:
            *ox = c->offset;
            *oy = gMapHeader.mapLayout->height;
            return TRUE;
        case CONNECTION_WEST:
            *ox = -other->mapLayout->width;
            *oy = c->offset;
            return TRUE;
        case CONNECTION_EAST:
            *ox = gMapHeader.mapLayout->width;
            *oy = c->offset;
            return TRUE;
        }
    }
    return FALSE;
}

/* Inside the view the field keeps objects in (event_object_movement.c,
 * GetObjectEventWindow), a little short of its edge. */
static bool8 InView(s16 x, s16 y)
{
    int west, east, north, south;
    s16 px = gSaveBlock1Ptr->pos.x + MAP_OFFSET, py = gSaveBlock1Ptr->pos.y + MAP_OFFSET;

    CtrFieldView_Window(CtrFieldView_Current(), VIEW_MARGIN, &west, &east, &north, &south);
    return x >= px - west && x <= px + east && y >= py - north && y <= py + south;
}

static u8 GraphicsFor(const struct PresenceState *st)
{
    u8 state = st->avatarState;

    if (state != PLAYER_AVATAR_STATE_MACH_BIKE && state != PLAYER_AVATAR_STATE_ACRO_BIKE
     && state != PLAYER_AVATAR_STATE_SURFING)
        state = PLAYER_AVATAR_STATE_NORMAL;
    return GetRivalAvatarGraphicsIdByStateIdAndGender(state, (st->flags & PF_FEMALE) ? FEMALE : MALE);
}

static bool8 HasBlob(struct Remote *r, struct ObjectEvent *obj)
{
    struct Sprite *blob;

    if (r->blob >= MAX_SPRITES)
        return FALSE;
    blob = &gSprites[r->blob];
    if (blob->inUse && blob->callback == UpdateSurfBlobFieldEffect && blob->data[2] == obj - gObjectEvents)
        return TRUE;
    r->blob = MAX_SPRITES;
    return FALSE;
}

static void UpdateBlob(struct Remote *r, struct ObjectEvent *obj, bool8 want)
{
    bool8 has = HasBlob(r, obj);

    if (want && !has)
    {
        gFieldEffectArguments[0] = obj->currentCoords.x;
        gFieldEffectArguments[1] = obj->currentCoords.y;
        gFieldEffectArguments[2] = obj - gObjectEvents;
        r->blob = FieldEffectStart(FLDEFF_SURF_BLOB);
        if (r->blob < MAX_SPRITES)
            SetSurfBlob_BobState(r->blob, BOB_PLAYER_AND_MON);
    }
    else if (!want && has)
    {
        DestroySprite(&gSprites[r->blob]);
        r->blob = MAX_SPRITES;
        gSprites[obj->spriteId].y2 = 0;
    }
}

static void Despawn(u32 slot)
{
    struct Remote *r = &sRemotes[slot];
    struct ObjectEvent *obj = FindAvatar(slot);

    if (obj != NULL)
    {
        UpdateBlob(r, obj, FALSE);
        RemoveObjectEventByLocalIdAndMap(obj->localId, obj->mapNum, obj->mapGroup);
    }
    r->queued = 0;
}

static void Teleport(struct Remote *r, struct ObjectEvent *obj, s16 x, s16 y)
{
    MoveObjectEventToMapCoords(obj, x, y);
    r->queued = 0;
}

static void Enqueue(struct Remote *r, struct ObjectEvent *obj, s16 x, s16 y, u8 speed)
{
    if (r->queued == QUEUE)
    {
        Teleport(r, obj, x, y);
        return;
    }
    r->queue[r->queued].x = x;
    r->queue[r->queued].y = y;
    r->queue[r->queued].speed = speed;
    r->queued++;
}

static u8 WalkAction(const struct Remote *r, u8 speed, u8 dir)
{
    switch (speed)
    {
    case SPEED_SLOW:
        return GetWalkSlowMovementAction(dir);
    case SPEED_FAST:
        /* Running shoes have frames of their own; bikes and water just go faster. */
        if (r->st.avatarState == PLAYER_AVATAR_STATE_NORMAL)
            return GetPlayerRunMovementAction(dir);
        return GetWalkFastMovementAction(dir);
    case SPEED_FASTER:
        return GetWalkFasterMovementAction(dir);
    default:
        return GetWalkNormalMovementAction(dir);
    }
}

/* Starts the next queued step once the last one is over. */
static void Advance(struct Remote *r, struct ObjectEvent *obj)
{
    struct QueuedStep step;
    s16 dx, dy;
    u8 dir;

    if (obj->heldMovementActive && !ObjectEventClearHeldMovementIfFinished(obj))
        return;
    if (r->queued == 0)
    {
        /* Stood still a moment (not just waiting for the next step, which
         * comes a little late over the link): standing, as it was sent.
         * The last step's walk or run frames are let go of too, held
         * otherwise on whichever frame it ended. */
        if (r->idleFrames < IDLE_FRAMES)
        {
            r->idleFrames++;
            return;
        }
        if (obj->facingDirection != r->st.facing && r->st.facing >= DIR_SOUTH && r->st.facing <= DIR_EAST)
            ObjectEventTurn(obj, r->st.facing);
        else if (obj->spriteId < MAX_SPRITES)
            StartSpriteAnimIfDifferent(&gSprites[obj->spriteId], GetFaceDirectionAnimNum(obj->facingDirection));
        return;
    }
    r->idleFrames = 0;
    step = r->queue[0];
    memmove(&r->queue[0], &r->queue[1], --r->queued * sizeof(step));
    dx = step.x - obj->currentCoords.x;
    dy = step.y - obj->currentCoords.y;
    if (dx == 0 && dy == 0)
        return;
    if (dx > 0)
        dir = DIR_EAST;
    else if (dx < 0)
        dir = DIR_WEST;
    else if (dy > 0)
        dir = DIR_SOUTH;
    else
        dir = DIR_NORTH;
    if (abs(dx) + abs(dy) == 1)
    {
        u8 speed = step.speed;

        /* Behind: a little faster, to catch up. */
        if (r->queued > 1 && speed < SPEED_FASTER)
            speed++;
        if (ObjectEventSetHeldMovement(obj, WalkAction(r, speed, dir)))
            Teleport(r, obj, step.x, step.y);
    }
    else if ((dx == 0 || dy == 0) && abs(dx) + abs(dy) == 2)
    {
        if (ObjectEventSetHeldMovement(obj, GetJump2MovementAction(dir)))
            Teleport(r, obj, step.x, step.y);
    }
    else
    {
        Teleport(r, obj, step.x, step.y);
    }
}

static void UpdateRemote(u32 slot, const struct NetPresencePeer *peer)
{
    struct Remote *r = &sRemotes[slot];
    struct ObjectEvent *obj = FindAvatar(slot);
    const struct PresenceState *st = &r->st;
    s16 ox, oy, x, y;
    u8 graphicsId;

    if (peer->len != sizeof(struct PresenceState) || ((const struct PresenceState *)peer->data)->version != STATE_VERSION)
    {
        if (obj != NULL)
            Despawn(slot);
        return;
    }
    memcpy(&r->st, peer->data, sizeof(r->st));
    if (!MapOrigin(st->mapGroup, st->mapNum, &ox, &oy) || (st->flags & PF_HIDDEN))
    {
        if (obj != NULL)
            Despawn(slot);
        r->placed = FALSE;
        return;
    }
    x = st->x + ox + MAP_OFFSET;
    y = st->y + oy + MAP_OFFSET;
    graphicsId = GraphicsFor(st);

    if (obj == NULL)
    {
        u8 id;

        r->placed = FALSE;
        if (!InView(x, y))
            return;
        FreeObjectEventSlotNearPlayer();
        id = SpawnSpecialObjectEventParameterized(graphicsId, MOVEMENT_TYPE_NONE, LOCALID_REMOTE_FIRST + slot,
                                                  x, y, st->elevation);
        if (id >= OBJECT_EVENTS_COUNT)
            return;
        obj = &gObjectEvents[id];
        if (st->facing >= DIR_SOUTH && st->facing <= DIR_EAST)
            ObjectEventTurn(obj, st->facing);
        r->graphicsId = graphicsId;
        r->blob = MAX_SPRITES;
        r->queued = 0;
        r->step = st->step;
        r->warp = st->warp;
        r->placed = TRUE;
        CtrLog_Write(CTR_LOG_GAME, "presence: player %u shown at %d,%d", peer->id, st->x + ox, st->y + oy);
    }
    else
    {
        /* Ground effects find their object by its map (follower_mon.c too). */
        obj->mapNum = gSaveBlock1Ptr->location.mapNum;
        obj->mapGroup = gSaveBlock1Ptr->location.mapGroup;
        if (graphicsId != r->graphicsId)
        {
            /* Not ObjectEventSetGraphicsId: it keeps the sprite's tiles,
             * allocated for the old picture (8 for 16x32), and a bike's
             * frames (16, 32x32) were copied on past them into the next
             * sprite's - a person nearby drawn in pieces, in the bike's
             * colours. Spawned again (next frame), with room for its own. */
            Despawn(slot);
            r->placed = FALSE;
            return;
        }
        if (!r->placed || st->warp != r->warp)
        {
            Teleport(r, obj, x, y);
        }
        else if (st->step != r->step)
        {
            u16 count = st->step - r->step;
            u16 s;

            if (count > TRAIL + 1)
            {
                Teleport(r, obj, x, y);
            }
            else
            {
                for (s = r->step + 1; s != (u16)(st->step + 1); s++)
                {
                    u16 back = st->step - s;

                    if (back == 0)
                        Enqueue(r, obj, x, y, st->speed);
                    else
                        Enqueue(r, obj, st->trail[back - 1][0] + ox + MAP_OFFSET,
                                st->trail[back - 1][1] + oy + MAP_OFFSET, st->speed);
                }
            }
        }
        r->step = st->step;
        r->warp = st->warp;
        r->placed = TRUE;
    }
    Advance(r, obj);
    UpdateBlob(r, obj, st->avatarState == PLAYER_AVATAR_STATE_SURFING);
}

static void UpdateRemotes(bool8 show)
{
    struct NetPresencePeer peers[NET_PRESENCE_MAX_PEERS];
    int n = show ? NetPresence_GetPeers(peers, NET_PRESENCE_MAX_PEERS) : 0;
    u32 i;
    int p;

    /* Players gone: their avatars go too. */
    for (i = 0; i < REMOTE_MAX; i++)
    {
        bool8 still = FALSE;

        if (!sRemotes[i].used)
        {
            /* An avatar nobody stands for (a session that ended). */
            if (FindAvatar(i) != NULL)
                Despawn(i);
            continue;
        }
        for (p = 0; p < n; p++)
            if (peers[p].id == sRemotes[i].peer)
                still = TRUE;
        if (!still)
        {
            CtrLog_Write(CTR_LOG_GAME, "presence: player %u gone", sRemotes[i].peer);
            Despawn(i);
            memset(&sRemotes[i], 0, sizeof(sRemotes[i]));
        }
    }
    /* Newcomers get a free slot. */
    for (p = 0; p < n; p++)
    {
        for (i = 0; i < REMOTE_MAX; i++)
            if (sRemotes[i].used && sRemotes[i].peer == peers[p].id)
                break;
        if (i == REMOTE_MAX)
        {
            for (i = 0; i < REMOTE_MAX && sRemotes[i].used; i++)
                ;
            if (i == REMOTE_MAX)
                continue;
            memset(&sRemotes[i], 0, sizeof(sRemotes[i]));
            sRemotes[i].used = TRUE;
            sRemotes[i].peer = peers[p].id;
            sRemotes[i].blob = MAX_SPRITES;
            CtrLog_Write(CTR_LOG_GAME, "presence: player %u joined", peers[p].id);
        }
        UpdateRemote(i, &peers[p]);
    }
}

void OverworldLink_Update(void)
{
    bool8 mayJoin, inRoom;

    if (gMain.callback2 != CB2_Overworld || !gObjectEvents[gPlayerAvatar.objectEventId].active)
        return;
    inRoom = LocalSession_InLinkRoom();
    mayJoin = !ArePlayerFieldControlsLocked() && !ScriptContext_IsEnabled() && !inRoom;
    NetPresence_Update(mayJoin);
    if (NetPresence_Status() == NET_PRESENCE_IN && !inRoom)
    {
        Publish();
        UpdateRemotes(TRUE);
    }
    else
    {
        sMe.valid = FALSE;
        UpdateRemotes(FALSE);
    }
    OverworldActivity_Update();
}
