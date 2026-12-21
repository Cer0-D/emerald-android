/*
 * Multiplayer mode's session over local wireless (3ds_net_presence.h): a
 * session of its own kind (LOCAL_KIND_OVERWORLD), the players' blocks in its
 * latest-state slots (LocalLink_SetState), so they never meet the emulated
 * adapter's messages and events.
 *
 * A link counter (Union Room, Direct Corner...) starts a session of its kind,
 * which leaves this one; and pausing the app ends any. Wanted, it is joined
 * again once the player walks freely outside the link rooms (mayJoin).
 */
#include <string.h>
#include "3ds_net_presence.h"
#include "3ds_local.h"
#include "3ds_log.h"
#include "constants/local_link.h"

#define RETRY_MS 2000   /* between attempts to join again */
#define INBOX 16

struct InMessage
{
    uint16_t from;
    uint8_t len;
    bool left;
    uint8_t data[NET_PRESENCE_MESSAGE_MAX];
};

static struct
{
    bool hold;
    bool wanted;
    bool ours;       /* the session asked for last was ours */
    uint8_t error;   /* NET_PRESENCE_FAILED / OTHER_BUILD / NO_PERMISSION when the last attempt failed */
    bool notice;     /* NO_PERMISSION not yet told (NetPresence_TakeNoPermissionNotice) */
    uint32_t retryAt;
} sP;

static bool InOurs(void);

static struct InMessage sInbox[INBOX];
static uint8_t sInHead, sInCount;

static void TakeEvents(void)
{
    struct LocalEvent ev;

    while (LocalLink_PollEvent(&ev))
    {
        struct InMessage *m;

        if (ev.type != LOCAL_EV_RECV && ev.type != LOCAL_EV_LEFT)
            continue;
        if (sInCount == INBOX)
        {
            CtrLog_Write(CTR_LOG_ERROR, "presence: inbox full, a message from %u dropped", ev.id);
            continue;
        }
        m = &sInbox[(sInHead + sInCount++) % INBOX];
        m->from = ev.id;
        m->left = ev.type == LOCAL_EV_LEFT;
        m->len = (uint8_t)(m->left ? 0 : ev.len < NET_PRESENCE_MESSAGE_MAX ? ev.len : NET_PRESENCE_MESSAGE_MAX);
        memcpy(m->data, ev.data, m->len);
        CtrLog_Write(CTR_LOG_GAME, "presence: %s from %u (%u bytes, type %u)", m->left ? "left" : "message",
                     m->from, m->len, m->len > 1 ? m->data[1] : 0);
    }
}

void NetPresence_HoldEvents(bool hold)
{
    sP.hold = hold;
}

bool NetPresence_EventsForGame(void)
{
    return !sP.hold && LocalLink_GetSessionKind() == LOCAL_KIND_OVERWORLD && LocalLink_InSession();
}

void NetPresence_Send(uint16_t peer, const void *data, uint32_t len)
{
    if (InOurs())
        LocalLink_Send(peer, data, len);
}

uint32_t NetPresence_Receive(uint16_t *from, void *out, bool *left)
{
    struct InMessage *m;

    if (sInCount == 0)
        return 0;
    m = &sInbox[sInHead];
    sInHead = (sInHead + 1) % INBOX;
    sInCount--;
    *from = m->from;
    *left = m->left;
    memcpy(out, m->data, m->len);
    return m->left ? 1 : m->len;
}

static bool InOurs(void)
{
    return LocalLink_GetSession() == LOCAL_SESSION_IN && LocalLink_GetSessionKind() == LOCAL_KIND_OVERWORLD;
}

void NetPresence_Start(void)
{
    if (sP.wanted)
        return;
    sP.wanted = true;
    sP.error = 0;
    sP.notice = false;
    sP.ours = false;
    sP.retryAt = 0;
    LocalLink_TakeRefusal(); /* a no from before this one */
    CtrLog_Write(CTR_LOG_GAME, "presence: multiplayer on");
}

void NetPresence_Stop(void)
{
    if (!sP.wanted && !sP.error)
        return;
    sP.wanted = false;
    sP.error = 0;
    if (sP.ours || InOurs())
        LocalLink_LeaveSession();
    sP.ours = false;
    CtrLog_Write(CTR_LOG_GAME, "presence: multiplayer off");
}

bool NetPresence_Wanted(void)
{
    return sP.wanted;
}

bool NetPresence_TakeNoPermissionNotice(void)
{
    bool notice = sP.notice;

    sP.notice = false;
    return notice;
}

uint8_t NetPresence_Status(void)
{
    if (!sP.wanted)
        return sP.error ? sP.error : NET_PRESENCE_OFF;
    return InOurs() ? NET_PRESENCE_IN : NET_PRESENCE_LOOKING;
}

int NetPresence_Players(void)
{
    struct LocalPeer peers[LOCAL_MAX_PEERS];

    if (!InOurs())
        return 0;
    return 1 + LocalLink_GetPeers(peers, LOCAL_MAX_PEERS);
}

void NetPresence_Update(bool mayJoin)
{
    uint8_t state, kind;
    uint32_t now;

    if (!sP.wanted)
        return;
    state = LocalLink_GetSession();
    kind = LocalLink_GetSessionKind();
    /* The player said no to what the system asked: off until they choose
     * MULTIPLAYER again. Tried again instead (the system's window pauses
     * the game, which ends the failed session as if nothing had happened),
     * the system asked over and over. */
    switch (LocalLink_TakeRefusal())
    {
    case LOCAL_REFUSED_PERMISSION:
        sP.wanted = false;
        sP.ours = false;
        sP.error = NET_PRESENCE_NO_PERMISSION;
        sP.notice = true;
        CtrLog_Write(CTR_LOG_GAME, "presence: the app wasn't granted the permissions");
        return;
    case LOCAL_REFUSED_WIRELESS_ON:
        sP.wanted = false;
        sP.ours = false;
        sP.error = NET_PRESENCE_FAILED;
        CtrLog_Write(CTR_LOG_GAME, "presence: the wireless was left off");
        return;
    }
    if (state == LOCAL_SESSION_OFF)
    {
        sP.wanted = false;
        sP.error = NET_PRESENCE_FAILED;
        return;
    }
    if (kind == LOCAL_KIND_OVERWORLD && state == LOCAL_SESSION_IN)
    {
        /* Messages between players (3ds_overworld_activity.c); left alone
         * while the game's link reads them. */
        if (!sP.hold)
            TakeEvents();
        sP.ours = true;
        return;
    }
    sInCount = 0;
    /* Looking (for us or a counter), or in a counter's session. */
    if (state == LOCAL_SESSION_SEARCHING || state == LOCAL_SESSION_IN)
        return;
    if (sP.ours && kind == LOCAL_KIND_OVERWORLD && (state == LOCAL_SESSION_FAILED || state == LOCAL_SESSION_OTHER_BUILD))
    {
        sP.wanted = false;
        sP.ours = false;
        sP.error = state == LOCAL_SESSION_FAILED ? NET_PRESENCE_FAILED : NET_PRESENCE_OTHER_BUILD;
        CtrLog_Write(CTR_LOG_GAME, "presence: %s", state == LOCAL_SESSION_FAILED ? "the wireless couldn't start"
                                                                                : "the players nearby have another build");
        return;
    }
    sP.ours = false;
    if (!mayJoin)
        return;
    now = LocalLink_Milliseconds();
    if (sP.retryAt && (int32_t)(now - sP.retryAt) < 0)
        return;
    sP.retryAt = now + RETRY_MS;
    sP.ours = true;
    CtrLog_Write(CTR_LOG_GAME, "presence: looking for players");
    LocalLink_StartSession(LOCAL_KIND_OVERWORLD);
}

void NetPresence_Publish(const void *data, uint32_t len)
{
    if (InOurs())
        LocalLink_SetState(data, len);
}

int NetPresence_GetPeers(struct NetPresencePeer *out, int max)
{
    struct LocalPeer peers[LOCAL_MAX_PEERS];
    int n, got = 0;

    if (!InOurs())
        return 0;
    n = LocalLink_GetPeers(peers, LOCAL_MAX_PEERS);
    for (int i = 0; i < n && got < max; i++)
    {
        struct NetPresencePeer *p = &out[got++];

        p->id = peers[i].id;
        p->ageMs = 0;
        p->len = (uint8_t)LocalLink_GetPeerState(p->id, p->data, sizeof(p->data), &p->ageMs);
    }
    return got;
}
