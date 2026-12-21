#ifndef CTR_NET_PRESENCE_H
#define CTR_NET_PRESENCE_H

/*
 * Multiplayer mode's session (Android): players who turned it on meet in
 * one session and each shares a small "where I am" block with the others,
 * the latest one replacing the last (3ds_overworld_link.c makes and reads
 * them). The game side only sees this header: today it runs over local
 * wireless (3ds_local.c, Bluetooth LE on Android), an internet link could
 * take its place behind the same calls.
 *
 * SDK-free.
 */
#include <stdbool.h>
#include <stdint.h>

enum
{
    NET_PRESENCE_OFF,         /* not wanted */
    NET_PRESENCE_LOOKING,     /* wanted: looking for the others, or hosting alone */
    NET_PRESENCE_IN,          /* in the session (NetPresence_Players: how many) */
    NET_PRESENCE_FAILED,      /* the wireless couldn't be started (off) */
    NET_PRESENCE_OTHER_BUILD, /* the players nearby have another build */
    NET_PRESENCE_NO_PERMISSION, /* the player didn't grant the app the permissions (Android) */
};

#define NET_PRESENCE_MAX_PEERS 3   /* four players */
#define NET_PRESENCE_DATA_MAX 48

struct NetPresencePeer
{
    uint16_t id;
    uint8_t len; /* 0: nothing from it yet */
    uint32_t ageMs;
    uint8_t data[NET_PRESENCE_DATA_MAX];
};

void NetPresence_Start(void);
void NetPresence_Stop(void);
bool NetPresence_Wanted(void);
uint8_t NetPresence_Status(void);
/* Once, after an attempt failed for want of the permissions: a window says
 * so (3ds_bottom_options.inc). */
bool NetPresence_TakeNoPermissionNotice(void);
int NetPresence_Players(void);   /* in the session, us included; 0 if not in one */
/* Once a frame from the field: keeps the session, joining it again when it
 * ended (a link counter took the wireless, the app was paused) and mayJoin. */
void NetPresence_Update(bool mayJoin);
void NetPresence_Publish(const void *data, uint32_t len);
int NetPresence_GetPeers(struct NetPresencePeer *out, int max);

/* Messages to one player, reliable and in order (asking to trade...). */
#define NET_PRESENCE_MESSAGE_MAX 32
void NetPresence_Send(uint16_t peer, const void *data, uint32_t len);
/* The next message, its length (0: none); from: who sent it. A player who
 * left comes as a message of length 0 with *left set. */
uint32_t NetPresence_Receive(uint16_t *from, void *out, bool *left);
/* While the game's own link runs over the session (a trade or a battle,
 * 3ds_rfu_adapter.c), the session's events are its own: not read here. */
void NetPresence_HoldEvents(bool hold);
/* The session's events are the presence layer's (multiplayer mode's
 * session, not held): the emulated adapter leaves them alone. */
bool NetPresence_EventsForGame(void);

#endif
