#ifndef CTR_OVERWORLD_LINK_H
#define CTR_OVERWORLD_LINK_H

/*
 * Multiplayer mode on the map (src/3ds_overworld_link.c): the other players
 * in the session walk around as object events of the port's own, seen on
 * the same map or one connected to it. They are solid, like other people.
 * For game translation units (after global.h).
 */
struct ObjectEvent;

/* Once a frame from CB1_Overworld. */
void OverworldLink_Update(void);
/* One of the other players: not saved, no script. */
bool8 OverworldLink_IsRemote(const struct ObjectEvent *objectEvent);
/* The camera crossed into a connected map: every object's coordinates moved. */
void OverworldLink_CameraShift(s16 dx, s16 dy);
/* The player one of those avatars stands for (its session id), 0 if none. */
u16 OverworldLink_PeerOf(const struct ObjectEvent *objectEvent);
/* That player's name (game characters, PLAYER_NAME_LENGTH + 1) and public
 * trainer id; FALSE if they shared none yet. */
bool8 OverworldLink_PeerInfo(u16 peer, u8 *name, u16 *trainerId);
struct ObjectEvent *OverworldLink_AvatarOf(u16 peer);
/* That player waits for a partner in a trainer battle (a co-op battle). */
bool8 OverworldLink_PeerCoopWaiting(u16 peer);

/* Trading and battling with another player (src/3ds_overworld_activity.c). */
/* Pressing A at another player's avatar: the script that asks them, or NULL. */
const u8 *OverworldActivity_TalkScript(const struct ObjectEvent *objectEvent);
/* Once a frame from the field, after OverworldLink_Update. */
void OverworldActivity_Update(void);
/* A trade or battle with another player is under way: it comes back to the
 * field this way, not through the link rooms (overworld.c, cable_club.c). */
bool8 OverworldActivity_Running(void);
void CB2_OverworldActivity_ReturnToField(void);
/* This player waits for a partner in a trainer battle. */
bool8 OverworldActivity_CoopWaiting(void);

#endif
