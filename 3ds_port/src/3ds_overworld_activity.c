/*
 * Trading and battling with another player met on the map (multiplayer
 * mode, 3ds_overworld_link.h).
 *
 * Player A presses A at player B's avatar. A gets TRADE / BATTLE (SINGLE,
 * DOUBLE) / CANCEL; B is held with "A interacted with you", which turns
 * into "A wants to trade" with ACCEPT / CANCEL once A has chosen. Their
 * games ask each other with messages over the session (3ds_net_presence.h).
 *
 * Accepted, the two link the way the Direct Corner and Mystery Gift do
 * (link_rfu_2.c), with nothing on screen: B leads a group of two, A joins
 * it. The emulated wireless adapter runs over the session they are already
 * in (3ds_rfu_adapter.c). Then the trade or the battle runs right from the
 * field, as in the Union Room: the trade menu, or the Colosseum's link
 * battle (cable_club.c, the party healed and given back after). Both come
 * back to the spot they left through CB2_OverworldActivity_ReturnToField,
 * not the link rooms' way.
 *
 * Both players' sides run in a script of their own (lockall, callnative,
 * waitstate, releaseall), so the field is held as when talking to anyone.
 *
 * Co-op battles (3ds_coop_battle.h) are set up here too. A player a trainer
 * stopped (the host) waits, "Waiting for other player...", the trainer's
 * script held where its battle starts; the others see it (PF_COOP in their
 * view of the host, 3ds_overworld_link.c). One who presses A at the host
 * (the helper) asks to join; accepted, the host leads the link, the helper
 * joins it, the two send each other their link player and the battle's
 * setup, and each starts its side of the battle. A on the host's own game
 * starts the battle alone instead.
 */
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "3ds_coop_battle.h"
#include "3ds_locale.h"
#include "3ds_locale_text.h"
#include "3ds_log.h"
#include "3ds_net_presence.h"
#include "3ds_overworld_link.h"
#include "event_object_movement.h"
#include "field_message_box.h"
#include "field_player_avatar.h"
#include "field_weather.h"
#include "link.h"
#include "link_rfu.h"
#include "load_save.h"
#include "main.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "pokemon.h"
#include "script.h"
#include "script_menu.h"
#include "script_pokemon_util.h"
#include "sound.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "trade.h"
#include "window.h"
#include "event_data.h"
#include "constants/cable_club.h"
#include "constants/songs.h"
#include "constants/union_room.h"

#define MSG_MAGIC 0x57
#define LINK_TIMEOUT_FRAMES (60 * 20)
#define END_WAIT_FRAMES 20
#define ANSWER_DELAY_FRAMES 60  /* the leader says yes this long after the member shows up */

enum
{
    M_REQUEST = 1, /* A -> B: A pressed A at B */
    M_BUSY,        /* B -> A: B can't answer now */
    M_CHOICE,      /* A -> B: what A wants (activity) */
    M_ACCEPT,      /* B -> A */
    M_DECLINE,     /* B -> A */
    M_CANCEL,      /* either way: closed */
    M_COOP_JOIN,   /* helper -> host: joining the host's battle */
};

enum { ACT_NONE, ACT_TRADE, ACT_SINGLE, ACT_DOUBLE };

enum
{
    ST_IDLE,
    ST_ASK_MENU,     /* A: TRADE / BATTLE / CANCEL */
    ST_BATTLE_MENU,  /* A: SINGLE / DOUBLE / CANCEL */
    ST_WAIT_ANSWER,  /* A: waiting for B */
    ST_WAIT_CHOICE,  /* B: waiting for A to choose */
    ST_ANSWER_MENU,  /* B: ACCEPT / CANCEL */
    ST_END_MESSAGE,  /* either: a last message, then closed */
    ST_LINK,         /* linking */
    ST_START,        /* linked: off to the trade or the battle */
    ST_RUNNING,      /* in it */
    ST_FINISH,       /* back on the field: the link closed */
    ST_COOP_WAIT,    /* host: waiting for a partner (A: alone) */
    ST_COOP_FAILED,  /* host: the link failed, then waiting again */
    ST_COOP_JOIN,    /* helper: asked the host, waiting for the answer */
    ST_COOP_LINK,    /* both: linking (the host leads) */
    ST_COOP_SETUP,   /* both: link players and the battle's setup sent */
    ST_COOP_BATTLE,  /* both: the co-op battle and its EXP (3ds_coop_battle.c) */
};

#define IS_COOP_STATE(state) ((state) >= ST_COOP_WAIT)

struct ActivityMessage
{
    u8 magic, type, activity, pad;
};

static struct
{
    u8 state;
    bool8 asker;      /* A (TRUE) or B */
    bool8 leader;     /* leads the link (B) */
    u16 peer;
    u8 peerName[PLAYER_NAME_LENGTH + 1];
    u16 peerTrainerId;
    u8 activity;
    u8 taskId;
    u8 menuWindow;
    u8 linkStep;
    u8 answerDelay;
    bool8 menuGate;   /* the menu waits for the button that opened it to be let go */
    u16 timer;
    u8 partnerName[RFU_USER_NAME_LENGTH + 1];
    u16 partnerTrainerId;
    u8 pending;       /* a message for the task (M_*), 0 none */
    u8 pendingActivity;
    bool8 peerLeft;
    bool8 coop;       /* a co-op battle's waiting or joining */
    u8 setupBlock;
} sA;

static u8 sScript[12];
static u8 sText[200];
static u8 sItemText[3][24];
static struct MenuAction sItems[3];

/* ---- Texts ---------------------------------------------------------------- */

/* '%' is the other player's name, '\n' a new line. */
static const char *const sTexts[] =
{
#define T_WHAT 0
    CTR_TEXT("What would you like to do\nwith %?", "¿Qué quieres hacer\ncon %?", "Que veux-tu faire\navec %?", "Cosa vuoi fare\ncon %?", "O que você quer fazer\ncom %?", "Was möchtest du\nmit % tun?", "What would you like to do\nwith %?"),
#define T_INTERACTED 1
    CTR_TEXT("% interacted with you.\nPress B to cancel.", "% quiere hablar contigo.\nPulsa B para cancelar.", "% veut te parler.\nAppuie sur B pour annuler.", "% vuole parlarti.\nPremi B per annullare.", "% quer falar com você.\nAperte B para cancelar.", "% spricht dich an.\nB zum Abbrechen.", "% interacted with you.\nPress B to cancel."),
#define T_WANTS_TRADE 2
    CTR_TEXT("% wants to trade.", "% quiere intercambiar.", "% veut échanger.", "% vuole scambiare.", "% quer trocar.", "% möchte tauschen.", "% wants to trade."),
#define T_WANTS_SINGLE 3
    CTR_TEXT("% wants a SINGLE BATTLE.", "% quiere un COMBATE INDIVIDUAL.", "% veut un COMBAT SIMPLE.", "% vuole una LOTTA SINGOLA.", "% quer uma BATALHA INDIVIDUAL.", "% will einen EINZELKAMPF.", "% wants a SINGLE BATTLE."),
#define T_WANTS_DOUBLE 4
    CTR_TEXT("% wants a DOUBLE BATTLE.", "% quiere un COMBATE DOBLE.", "% veut un COMBAT DOUBLE.", "% vuole una LOTTA IN DOPPIO.", "% quer uma BATALHA DUPLA.", "% will einen DOPPELKAMPF.", "% wants a DOUBLE BATTLE."),
#define T_WAITING 5
    CTR_TEXT("Waiting for %...", "Esperando a %...", "En attente de %...", "In attesa di %...", "Esperando %...", "Warte auf %...", "Waiting for %..."),
#define T_DECLINED 6
    CTR_TEXT("% declined.", "% ha dicho que no.", "% a refusé.", "% ha rifiutato.", "% recusou.", "% hat abgelehnt.", "% declined."),
#define T_CANCELLED 7
    CTR_TEXT("% cancelled.", "% ha cancelado.", "% a annulé.", "% ha annullato.", "% cancelou.", "% hat abgebrochen.", "% cancelled."),
#define T_BUSY 8
    CTR_TEXT("% is busy right now.", "% está ocupado ahora.", "% est occupé.", "% è occupato ora.", "% está ocupado agora.", "% ist gerade beschäftigt.", "% is busy right now."),
#define T_LEFT 9
    CTR_TEXT("% is gone.", "% se ha ido.", "% est parti.", "% se n'è andato.", "% saiu.", "% ist weg.", "% is gone."),
#define T_LINKING 10
    CTR_TEXT("Linking with %...", "Conectando con %...", "Connexion avec %...", "Collegamento con %...", "Conectando com %...", "Verbinde mit %...", "Linking with %..."),
#define T_LINK_FAILED 11
    CTR_TEXT("The link with % failed.", "La conexión con % falló.", "La connexion avec % a échoué.", "Il collegamento con % è fallito.", "A conexão com % falhou.", "Die Verbindung mit % schlug fehl.", "The link with % failed."),
#define T_NEED_TWO 12
    CTR_TEXT("You need at least two\nPOKéMON for that.", "Necesitas al menos dos\nPOKéMON para eso.", "Il te faut au moins deux\nPOKéMON pour ça.", "Servono almeno due\nPOKéMON per questo.", "Você precisa de pelo menos\ndois POKéMON para isso.", "Dafür brauchst du\nmindestens zwei POKéMON.", "You need at least two\nPOKéMON for that."),
#define T_COOP_WAITING 13
    CTR_TEXT("Waiting for other player...\nPress A to start alone.", "Esperando a otro jugador...\nPulsa A para empezar solo.", "En attente d'un autre joueur...\nA : commencer seul.", "In attesa di un altro giocatore...\nPremi A per iniziare da solo.", "Esperando outro jogador...\nAperte A para começar sozinho.", "Warte auf anderen Spieler...\nA: allein beginnen.", "Waiting for other player...\nPress A to start alone."),
#define T_COOP_JOINING 14
    CTR_TEXT("Joining %'s battle...", "Uniéndote al combate de %...", "Tu rejoins le combat de %...", "Ti unisci alla lotta di %...", "Entrando na batalha de %...", "Du hilfst % im Kampf...", "Joining %'s battle..."),
#define T_COOP_CANT 15
    CTR_TEXT("None of your first three\nPOKéMON can battle.", "Ninguno de tus tres primeros\nPOKéMON puede combatir.", "Aucun de tes trois premiers\nPOKéMON ne peut se battre.", "Nessuno dei tuoi primi tre\nPOKéMON può lottare.", "Nenhum dos seus três primeiros\nPOKéMON pode batalhar.", "Keines deiner ersten drei\nPOKéMON kann kämpfen.", "None of your first three\nPOKéMON can battle."),
};

static const char *const sTrade = CTR_TEXT("TRADE", "INTERCAMBIO", "ÉCHANGE", "SCAMBIO", "TROCA", "TAUSCH", "TRADE");
static const char *const sBattle = CTR_TEXT("BATTLE", "COMBATE", "COMBAT", "LOTTA", "BATALHA", "KAMPF", "BATTLE");
static const char *const sSingle = CTR_TEXT("SINGLE", "INDIVIDUAL", "SIMPLE", "SINGOLA", "INDIVIDUAL", "EINZEL", "SINGLE");
static const char *const sDouble = CTR_TEXT("DOUBLE", "DOBLE", "DOUBLE", "DOPPIO", "DUPLA", "DOPPEL", "DOUBLE");
static const char *const sAccept = CTR_TEXT("ACCEPT", "ACEPTAR", "ACCEPTER", "ACCETTA", "ACEITAR", "ANNEHMEN", "ACCEPT");
static const char *const sCancel = CTR_TEXT("CANCEL", "CANCELAR", "ANNULER", "ANNULLA", "CANCELAR", "ABBRECHEN", "CANCEL");

/* The text with the other player's name in it, in the game's characters. */
static const u8 *Compose(u32 id)
{
    const char *src = sTexts[id];
    u8 *out = sText;
    u8 *end = sText + sizeof(sText) - 1;
    char part[96];

    while (*src != '\0' && out < end)
    {
        size_t n = strcspn(src, "%\n");

        if (n > sizeof(part) - 1)
            n = sizeof(part) - 1;
        memcpy(part, src, n);
        part[n] = '\0';
        out += CtrLocale_ToGame(out, end - out, part);
        src += n;
        if (*src == '%')
        {
            out = StringCopy(out, sA.peerName);
            src++;
        }
        else if (*src == '\n' && out < end)
        {
            *out++ = CHAR_NEWLINE;
            src++;
        }
    }
    *out = EOS;
    return sText;
}

/* ---- Messages ------------------------------------------------------------- */

static void Send(u8 type, u8 activity)
{
    struct ActivityMessage m = {MSG_MAGIC, type, activity, 0};

    NetPresence_Send(sA.peer, &m, sizeof(m));
}

/* ---- The script both sides run -------------------------------------------- */

static void ScriptBegin(void);

static const u8 *ActivityScript(void)
{
    u32 address = (u32)(uintptr_t)ScriptBegin;   /* the game image is below 4 GiB (callnative reads 32 bits) */
    u8 *p = sScript;

    *p++ = 0x69;   /* lockall */
    *p++ = 0x23;   /* callnative ScriptBegin */
    *p++ = address & 0xFF;
    *p++ = (address >> 8) & 0xFF;
    *p++ = (address >> 16) & 0xFF;
    *p++ = address >> 24;
    *p++ = 0x27;   /* waitstate */
    *p++ = 0x6B;   /* releaseall */
    *p++ = 0x02;   /* end */
    return sScript;
}

/* ---- The windows ---------------------------------------------------------- */

static void ShowMessage(u32 id)
{
    if (!IsFieldMessageBoxHidden())
        HideFieldMessageBox();
    ShowFieldMessage(Compose(id));
}

static void SetItem(u32 i, const char *text)
{
    CtrLocale_ToGame(sItemText[i], sizeof(sItemText[i]), text);
    sItems[i].text = sItemText[i];
    sItems[i].func.void_u8 = NULL;
}

static void OpenMenu(u32 count)
{
    int width = 0;
    u32 i;
    int left;

    for (i = 0; i < count; i++)
        width = DisplayTextAndGetWidth(sItems[i].text, width);
    width = ConvertPixelWidthToTileWidth(width);
    left = ScriptMenu_AdjustLeftCoordFromWidth(20, width);
    sA.menuWindow = CreateWindowFromRect(left, 6, width, count * 2);
    SetStandardWindowBorderStyle(sA.menuWindow, FALSE);
    PrintMenuTable(sA.menuWindow, count, sItems);
    InitMenuInUpperLeftCornerNormal(sA.menuWindow, count, 0);
    ScheduleBgCopyTilemapToVram(0);
    sA.menuGate = TRUE;
}

/* The menu's choice. Not before the button that opened it (the A that
 * talked to the other player, or chose BATTLE) is let go: read on the
 * frame it opened, that press chose its first line, TRADE. */
static s8 MenuInput(void)
{
    if (sA.menuGate)
    {
        if (!JOY_HELD(A_BUTTON | B_BUTTON))
            sA.menuGate = FALSE;
        return MENU_NOTHING_CHOSEN;
    }
    return Menu_ProcessInputNoWrap();
}

static void CloseMenu(void)
{
    if (sA.menuWindow == WINDOW_NONE)
        return;
    ClearStdWindowAndFrameToTransparent(sA.menuWindow, TRUE);
    RemoveWindow(sA.menuWindow);
    sA.menuWindow = WINDOW_NONE;
}

static void OpenAskMenu(void)
{
    SetItem(0, sTrade);
    SetItem(1, sBattle);
    SetItem(2, sCancel);
    OpenMenu(3);
}

static void OpenBattleMenu(void)
{
    SetItem(0, sSingle);
    SetItem(1, sDouble);
    SetItem(2, sCancel);
    OpenMenu(3);
}

static void OpenAnswerMenu(void)
{
    SetItem(0, sAccept);
    SetItem(1, sCancel);
    OpenMenu(2);
}

/* ---- Ending --------------------------------------------------------------- */

static void Finish(void)
{
    CloseMenu();
    if (!IsFieldMessageBoxHidden())
        HideFieldMessageBox();
    if (sA.taskId != TASK_NONE)
        DestroyTask(sA.taskId);
    sA.taskId = TASK_NONE;
    sA.state = ST_IDLE;
    sA.pending = 0;
    sA.coop = FALSE;
    ScriptContext_Enable();
}

/* A last message (or none), then the script ends. */
static void EndWith(u32 id)
{
    CloseMenu();
    ShowMessage(id);
    sA.timer = 0;
    sA.state = ST_END_MESSAGE;
}

static u8 PartyCount(void)
{
    return CalculatePlayerPartyCount();
}

static bool8 NeedsTwo(u8 activity)
{
    return activity == ACT_TRADE || activity == ACT_DOUBLE;
}

/* ---- The link ------------------------------------------------------------- */

static u8 LinkActivity(void)
{
    if (sA.coop)
        return ACTIVITY_BATTLE_MULTI;
    switch (sA.activity)
    {
    case ACT_TRADE: return ACTIVITY_TRADE;
    case ACT_DOUBLE: return ACTIVITY_BATTLE_DOUBLE;
    default: return ACTIVITY_BATTLE_SINGLE;
    }
}

static void LinkBegin(void)
{
    /* The adapter reads the session's events from now. */
    NetPresence_HoldEvents(TRUE);
    SetHostRfuGameData(LinkActivity(), 0, FALSE);
    SetWirelessCommType1();
    OpenLink();
    if (sA.leader)
        InitializeRfuLinkManager_LinkLeader(2);
    else
        InitializeRfuLinkManager_JoinGroup();
    sA.linkStep = 0;
    sA.timer = 0;
    CtrLog_Write(CTR_LOG_GAME, "activity: linking as the %s", sA.leader ? "leader" : "member");
}

static void LinkAbandon(void)
{
    CloseLink();
    SetWirelessCommType0();
    NetPresence_HoldEvents(FALSE);
}

/* The other player as the wireless link lists them: a child that asked to
 * join (leader), or a group leader (member). The one with their trainer id
 * and name; the only one there otherwise (the same save on both systems). */
static bool8 FindPartner(void)
{
    bool8 found = FALSE;
    u32 i;

    for (i = 0; i < RFU_CHILD_MAX; i++)
    {
        struct RfuGameData data;
        u8 name[RFU_USER_NAME_LENGTH + 1];
        u16 trainerId;
        bool8 exact;

        memset(name, 0, sizeof(name));
        Rfu_GetCompatiblePlayerData(&data, name, i);
        if (name[0] == 0 || name[0] == EOS)
            continue;
        trainerId = data.compatibility.playerTrainerId[0] | (data.compatibility.playerTrainerId[1] << 8);
        exact = trainerId == sA.peerTrainerId;
        if (!found || exact)
        {
            memcpy(sA.partnerName, name, RFU_USER_NAME_LENGTH);
            sA.partnerName[RFU_USER_NAME_LENGTH] = EOS;
            sA.partnerTrainerId = trainerId;
            found = TRUE;
            if (exact)
                break;
        }
    }
    return found;
}

/* TRUE once linked; sets failed when it can't be. */
static bool8 LinkStep(bool8 *failed)
{
    u8 status = RfuGetStatus();

    *failed = FALSE;
    if (sA.timer % 60 == 0)
        CtrLog_Write(CTR_LOG_GAME, "activity: link step %u, status %u, rfu state %u, %s, players %u, exchange %u, linked %u",
                     sA.linkStep, status, gRfu.state, gRfu.parentChild == MODE_PARENT ? "parent" : "child",
                     gRfu.playerCount, gRfu.playerExchangeActive, gReceivedRemoteLinkPlayers);
    if (++sA.timer > LINK_TIMEOUT_FRAMES)
    {
        CtrLog_Write(CTR_LOG_ERROR, "activity: linking timed out (step %u, status %u)", sA.linkStep, status);
        *failed = TRUE;
        return FALSE;
    }
    if (sA.leader)
    {
        switch (sA.linkStep)
        {
        case 0:
            if (FindPartner())
            {
                sA.answerDelay = 0;
                sA.linkStep = 4;
            }
            break;
        case 4:
            /* Listed once its name came; it only listens for the answer
             * once it knows the name arrived (link_rfu_2.c, LinkManagerCB_Child,
             * LMAN_MSG_CHILD_NAME_SEND_COMPLETED). The Direct Corner's leader
             * says yes on a YES/NO prompt meanwhile; an answer at once was
             * lost, the member left waiting for it. */
            if (++sA.answerDelay >= ANSWER_DELAY_FRAMES)
            {
                if (!FindPartner())
                {
                    sA.linkStep = 0;
                    break;
                }
                SendRfuStatusToPartner(RFU_STATUS_JOIN_GROUP_OK, sA.partnerTrainerId, sA.partnerName);
                sA.linkStep = 1;
            }
            break;
        case 1:
            switch (WaitSendRfuStatusToPartner(sA.partnerTrainerId, sA.partnerName))
            {
            case 1:
                LinkRfu_StopManagerAndFinalizeSlots();
                sA.linkStep = 2;
                break;
            case 2:
                RfuSetStatus(RFU_STATUS_OK, 0);
                sA.linkStep = 0;
                break;
            }
            break;
        case 2:
            /* The manager stops on its own time; only then can the slots be
             * finalized (WaitRfuState moves RFUSTATE_PARENT_FINALIZE_START on,
             * and does nothing before it). The Mystery Gift's leader waits two
             * seconds and asks once; asked every frame here until it takes. */
            if (LmanAcceptSlotFlagIsNotZero() && WaitRfuState(FALSE))
                sA.linkStep = 3;
            break;
        case 3:
            if (status == RFU_STATUS_FATAL_ERROR || status == RFU_STATUS_CONNECTION_ERROR)
            {
                *failed = TRUE;
                return FALSE;
            }
            if (gReceivedRemoteLinkPlayers)
            {
                UpdateGameData_GroupLockedIn(TRUE);
                return TRUE;
            }
            break;
        }
        return FALSE;
    }
    switch (sA.linkStep)
    {
    case 0:
        if (FindPartner())
        {
            UpdateGameData_SetActivity(LinkActivity(), 0, TRUE);
            CreateTask_RfuReconnectWithParent(sA.partnerName, sA.partnerTrainerId);
            sA.linkStep = 1;
        }
        break;
    case 1:
        if (gReceivedRemoteLinkPlayers)
        {
            RfuSetStatus(RFU_STATUS_OK, 0);
            return TRUE;
        }
        if (status == RFU_STATUS_FATAL_ERROR || status == RFU_STATUS_CONNECTION_ERROR || status == RFU_STATUS_JOIN_GROUP_NO)
        {
            *failed = TRUE;
            return FALSE;
        }
        if (status == RFU_STATUS_JOIN_GROUP_OK)
            RfuSetStatus(RFU_STATUS_OK, 0);
        break;
    }
    return FALSE;
}

/* ---- Off to the trade or the battle --------------------------------------- */

#ifdef PLATFORM_3DS
void CtrBottom_KeepWorld(void); /* 3ds_bottom_ui.c: the world stays on top during the trade menu */
#endif
void CableClub_StartWirelessBattle(void); /* cable_club.c */

static void StartActivity(void)
{
    gLocalLinkPlayerId = GetMultiplayerId();
    gFieldLinkPlayerCount = GetLinkPlayerCount();
    /* Where a save during it puts the player back: the trade's and the link
     * battle's saves continue from the dynamic warp (trade.c, save.c:
     * SetContinueGameWarpStatusToDynamicWarp), which a link counter sets to
     * its front before the link room. Not set, it was whatever the last
     * counter or warp left: a link cut off before its next save (the app
     * closed in a battle) came back to that Pokemon Center or the Frontier,
     * behind a counter. Here: this very tile.
     * Not through SetDynamicWarp: it passes x and y as s8 (made for the link
     * rooms' small maps), and on a tall route (Route 111, y 139) the tile
     * wrapped to y -117, the save loading the player into a wall. */
    gSaveBlock1Ptr->dynamicWarp.mapGroup = gSaveBlock1Ptr->location.mapGroup;
    gSaveBlock1Ptr->dynamicWarp.mapNum = gSaveBlock1Ptr->location.mapNum;
    gSaveBlock1Ptr->dynamicWarp.warpId = WARP_ID_NONE;
    gSaveBlock1Ptr->dynamicWarp.x = gSaveBlock1Ptr->pos.x;
    gSaveBlock1Ptr->dynamicWarp.y = gSaveBlock1Ptr->pos.y;
    sA.state = ST_RUNNING;
    if (sA.taskId != TASK_NONE)
        DestroyTask(sA.taskId);
    sA.taskId = TASK_NONE;
    CtrLog_Write(CTR_LOG_GAME, "activity: linked (player %u of %u), starting", gLocalLinkPlayerId, gFieldLinkPlayerCount);
    if (sA.activity == ACT_TRADE)
    {
#ifdef PLATFORM_3DS
        CtrBottom_KeepWorld();
#endif
        SetMainCallback2(CB2_StartCreateTradeMenu);
    }
    else
    {
        /* As the Colosseum: the party healed for it, and as it was after. */
        HealPlayerParty();
        SavePlayerParty();
        LoadPlayerBag();
        gSpecialVar_0x8004 = sA.activity == ACT_DOUBLE ? USING_DOUBLE_BATTLE : USING_SINGLE_BATTLE;
        /* Each player's side of the field, as the Colosseum's seat gives it
         * (cable_club.c, Task_EnterCableClubSeat: SetLocalLinkPlayerId). Both
         * 0, the battle looked for an opponent on side 1 that wasn't there,
         * and its name in the messages was whatever lay past the players. */
        SetLocalLinkPlayerId(GetMultiplayerId());
        CableClub_StartWirelessBattle();
    }
}

/* ---- The task ------------------------------------------------------------- */

/* A chose: told to B, then waiting for the answer. */
static void Choose(u8 activity)
{
    sA.activity = activity;
    if (NeedsTwo(activity) && PartyCount() < 2)
    {
        Send(M_CANCEL, 0);
        EndWith(T_NEED_TWO);
        return;
    }
    Send(M_CHOICE, activity);
    ShowMessage(T_WAITING);
    sA.state = ST_WAIT_ANSWER;
}

static void CoopStep(u8 got);

static void Task_Activity(u8 taskId)
{
    s8 choice;
    u8 got = sA.pending;

    sA.pending = 0;
    if (IS_COOP_STATE(sA.state))
    {
        CoopStep(got);
        return;
    }
    if (sA.peerLeft && sA.state != ST_END_MESSAGE && sA.state < ST_LINK)
    {
        sA.peerLeft = FALSE;
        EndWith(T_LEFT);
        return;
    }

    switch (sA.state)
    {
    case ST_ASK_MENU:
        if (got == M_BUSY)
        {
            EndWith(T_BUSY);
            break;
        }
        if (got == M_CANCEL)
        {
            EndWith(T_CANCELLED);
            break;
        }
        choice = MenuInput();
        if (choice == MENU_NOTHING_CHOSEN)
            break;
        CloseMenu();
        if (choice == 0)
        {
            Choose(ACT_TRADE);
        }
        else if (choice == 1)
        {
            OpenBattleMenu();
            sA.state = ST_BATTLE_MENU;
        }
        else
        {
            Send(M_CANCEL, 0);
            Finish();
        }
        break;
    case ST_BATTLE_MENU:
        if (got == M_BUSY || got == M_CANCEL)
        {
            EndWith(got == M_BUSY ? T_BUSY : T_CANCELLED);
            break;
        }
        choice = MenuInput();
        if (choice == MENU_NOTHING_CHOSEN)
            break;
        CloseMenu();
        if (choice == 0 || choice == 1)
        {
            Choose(choice == 0 ? ACT_SINGLE : ACT_DOUBLE);
        }
        else
        {
            Send(M_CANCEL, 0);
            Finish();
        }
        break;
    case ST_WAIT_ANSWER:
        if (got == M_ACCEPT)
        {
            ShowMessage(T_LINKING);
            sA.leader = FALSE;
            LinkBegin();
            sA.state = ST_LINK;
        }
        else if (got == M_DECLINE || got == M_CANCEL || got == M_BUSY)
        {
            EndWith(got == M_DECLINE ? T_DECLINED : got == M_BUSY ? T_BUSY : T_CANCELLED);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            Send(M_CANCEL, 0);
            Finish();
        }
        break;
    case ST_WAIT_CHOICE:
        if (got == M_CHOICE)
        {
            sA.activity = sA.pendingActivity;
            ShowMessage(sA.activity == ACT_TRADE ? T_WANTS_TRADE : sA.activity == ACT_DOUBLE ? T_WANTS_DOUBLE : T_WANTS_SINGLE);
            OpenAnswerMenu();
            sA.state = ST_ANSWER_MENU;
        }
        else if (got == M_CANCEL)
        {
            EndWith(T_CANCELLED);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            PlaySE(SE_SELECT);
            Send(M_CANCEL, 0);
            Finish();
        }
        break;
    case ST_ANSWER_MENU:
        if (got == M_CANCEL)
        {
            EndWith(T_CANCELLED);
            break;
        }
        choice = MenuInput();
        if (choice == MENU_NOTHING_CHOSEN)
            break;
        CloseMenu();
        if (choice != 0)
        {
            Send(M_DECLINE, 0);
            Finish();
        }
        else if (NeedsTwo(sA.activity) && PartyCount() < 2)
        {
            Send(M_DECLINE, 0);
            EndWith(T_NEED_TWO);
        }
        else
        {
            Send(M_ACCEPT, 0);
            ShowMessage(T_LINKING);
            sA.leader = TRUE;
            LinkBegin();
            sA.state = ST_LINK;
        }
        break;
    case ST_END_MESSAGE:
        if (++sA.timer >= END_WAIT_FRAMES && JOY_NEW(A_BUTTON | B_BUTTON))
            Finish();
        break;
    case ST_LINK:
    {
        bool8 failed;

        if (LinkStep(&failed))
        {
            sA.state = ST_START;
            sA.timer = 0;
        }
        else if (failed)
        {
            LinkAbandon();
            EndWith(T_LINK_FAILED);
        }
        break;
    }
    case ST_START:
        if (!IsFieldMessageBoxHidden())
            HideFieldMessageBox();
        if (sA.activity == ACT_TRADE)
        {
            if (sA.timer++ == 0)
                FadeScreen(FADE_TO_BLACK, 0);
            else if (!gPaletteFade.active)
                StartActivity();
        }
        else
        {
            /* The battle's own task fades out. */
            StartActivity();
        }
        break;
    }
}

static void TurnTo(u16 peer)
{
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];
    struct ObjectEvent *other = OverworldLink_AvatarOf(peer);
    s16 dx, dy;
    u8 dir;

    if (other == NULL)
        return;
    dx = other->currentCoords.x - player->currentCoords.x;
    dy = other->currentCoords.y - player->currentCoords.y;
    if (dx == 0 && dy == 0)
        return;
    if (abs(dx) > abs(dy))
        dir = dx > 0 ? DIR_EAST : DIR_WEST;
    else
        dir = dy > 0 ? DIR_SOUTH : DIR_NORTH;
    ObjectEventTurn(player, dir);
}

/* The script's callnative: the windows of this side. */
static void ScriptBegin(void)
{
    sA.taskId = CreateTask(Task_Activity, 80);
    sA.menuWindow = WINDOW_NONE;
    sA.peerLeft = FALSE;
    if (sA.coop)
    {
        TurnTo(sA.peer);
        if (!CoopBattle_FirstThreeCanFight())
        {
            EndWith(T_COOP_CANT);
            return;
        }
        Send(M_COOP_JOIN, 0);
        ShowMessage(T_COOP_JOINING);
        sA.state = ST_COOP_JOIN;
    }
    else if (sA.asker)
    {
        Send(M_REQUEST, 0);
        ShowMessage(T_WHAT);
        OpenAskMenu();
        sA.state = ST_ASK_MENU;
    }
    else
    {
        TurnTo(sA.peer);
        PlaySE(SE_PIN);
        ShowMessage(T_INTERACTED);
        sA.state = ST_WAIT_CHOICE;
    }
}

/* ---- From the game -------------------------------------------------------- */

const u8 *OverworldActivity_TalkScript(const struct ObjectEvent *objectEvent)
{
    u16 peer = OverworldLink_PeerOf(objectEvent);

    if (peer == 0 || sA.state != ST_IDLE || NetPresence_Status() != NET_PRESENCE_IN)
    {
        CtrLog_Write(CTR_LOG_GAME, "activity: not asking (local id %u, peer %u, state %u, presence %u)",
                     objectEvent->localId, peer, sA.state, NetPresence_Status());
        return NULL;
    }
    memset(sA.peerName, EOS, sizeof(sA.peerName));
    OverworldLink_PeerInfo(peer, sA.peerName, &sA.peerTrainerId);
    sA.peer = peer;
    sA.asker = TRUE;
    sA.activity = ACT_NONE;
    sA.pending = 0;
    sA.taskId = TASK_NONE;
    sA.coop = OverworldLink_PeerCoopWaiting(peer);
    sA.state = sA.coop ? ST_COOP_JOIN : ST_ASK_MENU;   /* ScriptBegin opens it */
    CtrLog_Write(CTR_LOG_GAME, sA.coop ? "activity: joining player %u's battle" : "activity: asking player %u", peer);
    return ActivityScript();
}

bool8 OverworldActivity_Running(void)
{
    return sA.state == ST_RUNNING;
}

/* Back from the trade menu or the battle (after its save): the link closed
 * as the Union Room does (CB2_ReturnFromUnionRoomBattle), then the field. */
void CB2_OverworldActivity_ReturnToField(void)
{
    switch (gMain.state)
    {
    case 0:
        if (gReceivedRemoteLinkPlayers)
            SetCloseLinkCallback();
        gMain.state++;
        break;
    case 1:
        if (!gReceivedRemoteLinkPlayers)
        {
            /* As CB2_ReturnToFieldFromMultiplayer, but to the field as it
             * is alone: CB2_ReturnToFieldLocal leaves callback1 as it found
             * it, and the trade or battle left none (the field stood still,
             * nobody could walk). The script that held it goes too. */
            sA.state = ST_FINISH;
            StopMapMusic();   /* the trade's or the battle's; the map's again once back */
            SetMainCallback1(CB1_Overworld);
            ScriptContext_Init();
            UnlockPlayerFieldControls();
            SetMainCallback2(CB2_ReturnToField);
        }
        break;
    }
    RunTasks();
}

/* Is this player free to be asked: walking about, nothing on screen. */
static bool8 FreeToAsk(void)
{
    return sA.state == ST_IDLE && gMain.callback2 == CB2_Overworld && !ScriptContext_IsEnabled()
        && !ArePlayerFieldControlsLocked() && !gPaletteFade.active;
}

static void HandleMessage(u16 from, const struct ActivityMessage *m)
{
    if (m->type == M_COOP_JOIN)
    {
        struct ActivityMessage busy = {MSG_MAGIC, M_BUSY, 0, 0};

        if (sA.state == ST_COOP_WAIT && sA.peer == 0 && sA.pending == 0)
        {
            memset(sA.peerName, EOS, sizeof(sA.peerName));
            OverworldLink_PeerInfo(from, sA.peerName, &sA.peerTrainerId);
            sA.peer = from;
            sA.peerLeft = FALSE;
            sA.pending = M_COOP_JOIN;
            Send(M_ACCEPT, 0);
            CtrLog_Write(CTR_LOG_GAME, "activity: player %u joins the battle", from);
        }
        else
        {
            NetPresence_Send(from, &busy, sizeof(busy));
            CtrLog_Write(CTR_LOG_GAME, "activity: player %u would join, not waiting", from);
        }
        return;
    }
    if (IS_COOP_STATE(sA.state) && sA.state != ST_COOP_WAIT && sA.state != ST_COOP_BATTLE)
    {
        if (from == sA.peer)
            sA.pending = m->type;
        else if (m->type == M_REQUEST)
        {
            struct ActivityMessage busy = {MSG_MAGIC, M_BUSY, 0, 0};

            NetPresence_Send(from, &busy, sizeof(busy));
        }
        return;
    }
    if (m->type == M_REQUEST)
    {
        if (!FreeToAsk())
        {
            struct ActivityMessage busy = {MSG_MAGIC, M_BUSY, 0, 0};

            NetPresence_Send(from, &busy, sizeof(busy));
            CtrLog_Write(CTR_LOG_GAME, "activity: player %u asked, busy", from);
            return;
        }
        memset(sA.peerName, EOS, sizeof(sA.peerName));
        OverworldLink_PeerInfo(from, sA.peerName, &sA.peerTrainerId);
        sA.peer = from;
        sA.asker = FALSE;
        sA.activity = ACT_NONE;
        sA.pending = 0;
        sA.taskId = TASK_NONE;
        sA.state = ST_WAIT_CHOICE;
        CtrLog_Write(CTR_LOG_GAME, "activity: player %u asks", from);
        ScriptContext_SetupScript(ActivityScript());
        return;
    }
    if (from != sA.peer || sA.state == ST_IDLE || sA.state >= ST_LINK)
        return;
    if (m->type == M_CHOICE)
        sA.pendingActivity = m->activity;
    sA.pending = m->type;
}

void OverworldActivity_Update(void)
{
    u8 data[NET_PRESENCE_MESSAGE_MAX];
    u16 from;
    bool left;

    /* A co-op battle cut off (its link failed, the game was reset): the
     * session's events back, the scripts that waited for it gone. */
    if (CoopBattle_ForgetIfCutOff())
    {
        LinkAbandon();
        ScriptContext_Init();
        UnlockPlayerFieldControls();
        UnfreezeObjectEvents();
        sA.state = ST_IDLE;
        sA.coop = FALSE;
        sA.taskId = TASK_NONE;
        return;
    }

    if (sA.state == ST_FINISH && gMain.callback2 == CB2_Overworld)
    {
        LinkAbandon();
        /* Held by the script's lockall, which ended with the activity. */
        UnfreezeObjectEvents();
        Overworld_PlaySpecialMapMusic();
        sA.state = ST_IDLE;
        CtrLog_Write(CTR_LOG_GAME, "activity: back on the field");
        return;
    }
    /* Back on the field with no link, though the trade or battle never came
     * back through CB2_OverworldActivity_ReturnToField: the link was cut off
     * and the game dealt with it its own way (its link error, a reset, the
     * save loaded again). Left as it was, this player could no longer ask or
     * be asked: the session's events stayed held for the adapter. */
    if (sA.state == ST_RUNNING && gMain.callback2 == CB2_Overworld && !gReceivedRemoteLinkPlayers
     && !ScriptContext_IsEnabled())
    {
        LinkAbandon();
        /* Our script may still be waiting (waitstate), the player held. */
        ScriptContext_Init();
        UnlockPlayerFieldControls();
        UnfreezeObjectEvents();
        sA.state = ST_IDLE;
        sA.taskId = TASK_NONE;
        CtrLog_Write(CTR_LOG_ERROR, "activity: the link ended without coming back here: cleared");
        return;
    }
    while (NetPresence_Receive(&from, data, &left))
    {
        if (left)
        {
            if (from == sA.peer && sA.state != ST_IDLE)
                sA.peerLeft = TRUE;
            continue;
        }
        if (data[0] == MSG_MAGIC)
            HandleMessage(from, (const struct ActivityMessage *)data);
    }
    /* The session ended under the asking (the other went out of range...). */
    if (sA.state != ST_IDLE && sA.state < ST_LINK && NetPresence_Status() != NET_PRESENCE_IN)
        sA.peerLeft = TRUE;
    if ((sA.state == ST_COOP_JOIN || (sA.state == ST_COOP_WAIT && sA.peer != 0))
     && NetPresence_Status() != NET_PRESENCE_IN)
        sA.peerLeft = TRUE;
}

/* ---- Co-op battles -------------------------------------------------------- */

#define COOP_SETUP_TIMEOUT_FRAMES (60 * 15)

static void CoopShowWaiting(void)
{
    sA.peer = 0;
    sA.peerLeft = FALSE;
    sA.pending = 0;
    sA.menuGate = TRUE;   /* the A that closed the trainer's words */
    ShowMessage(T_COOP_WAITING);
    sA.state = ST_COOP_WAIT;
}

/* 3ds_coop_battle.c: a trainer battle about to start, another player in the
 * session. The trainer's script is held (as its battle start holds it) and
 * this player waits. */
bool8 OverworldActivity_CoopWaitBegin(bool8 rematch)
{
    (void)rematch;
    if (sA.state != ST_IDLE)
        return FALSE;
    memset(sA.peerName, EOS, sizeof(sA.peerName));
    sA.coop = TRUE;
    sA.asker = FALSE;
    sA.leader = TRUE;
    sA.menuWindow = WINDOW_NONE;
    sA.taskId = CreateTask(Task_Activity, 80);
    CoopShowWaiting();
    CtrLog_Write(CTR_LOG_GAME, "activity: waiting for a partner for the trainer battle");
    return TRUE;
}

bool8 OverworldActivity_CoopWaiting(void)
{
    return sA.state == ST_COOP_WAIT && sA.peer == 0;
}

/* The link failed or the other left: the host waits again, the helper is told. */
static void CoopLinkFailed(u32 message)
{
    if (sA.state == ST_COOP_LINK || sA.state == ST_COOP_SETUP)
        LinkAbandon();
    if (sA.leader)
    {
        ShowMessage(message);
        sA.timer = 0;
        sA.state = ST_COOP_FAILED;
    }
    else
    {
        EndWith(message);
    }
}

/* The link players and the setup, both ways, as the Colosseum's battles
 * send theirs (cable_club.c, Task_StartWirelessCableClubBattle). */
static bool8 CoopSetupStep(bool8 *failed)
{
    *failed = FALSE;
    if (++sA.timer > COOP_SETUP_TIMEOUT_FRAMES || !gReceivedRemoteLinkPlayers)
    {
        CtrLog_Write(CTR_LOG_ERROR, "activity: co-op setup failed (step %u, block %u)", sA.linkStep, sA.setupBlock);
        *failed = TRUE;
        return FALSE;
    }
    switch (sA.linkStep)
    {
    case 0:
        gLinkType = LINKTYPE_BATTLE;
        ClearLinkCallback_2();
        CoopBattle_BuildSetup(sA.leader);
        sA.setupBlock = 0;
        sA.linkStep++;
        break;
    case 1:
        if (IsLinkTaskFinished() && SendBlock(0, &gLocalLinkPlayer, sizeof(gLocalLinkPlayer)))
            sA.linkStep++;
        break;
    case 2:
        if (GetBlockReceivedStatus() == GetLinkPlayerCountAsBitFlags())
        {
            u32 i;

            for (i = 0; i < GetLinkPlayerCount(); i++)
            {
                gLinkPlayers[i] = *(struct LinkPlayer *)gBlockRecvBuffer[i];
                ConvertLinkPlayerName(&gLinkPlayers[i]);
                ResetBlockReceivedFlag(i);
            }
            sA.linkStep++;
        }
        break;
    case 3:
    {
        u16 size;
        const void *block = CoopBattle_SetupBlock(sA.setupBlock, &size);

        if (IsLinkTaskFinished() && SendBlock(0, block, size))
            sA.linkStep++;
        break;
    }
    case 4:
        if ((GetBlockReceivedStatus() & 3) == 3)
        {
            u16 size;
            bool8 ok;

            CoopBattle_SetupBlock(sA.setupBlock, &size);
            ok = CoopBattle_TakeSetupBlock(sA.setupBlock, gBlockRecvBuffer[sA.leader ? 1 : 0], size);
            ResetBlockReceivedFlags();
            if (!ok)
            {
                CtrLog_Write(CTR_LOG_ERROR, "activity: co-op setup block %u not understood", sA.setupBlock);
                *failed = TRUE;
                return FALSE;
            }
            if (++sA.setupBlock < COOP_SETUP_BLOCKS)
                sA.linkStep = 3;
            else
                sA.linkStep++;
        }
        break;
    case 5:
        SetLinkStandbyCallback();
        sA.linkStep++;
        break;
    case 6:
        if (IsLinkTaskFinished())
            return TRUE;
        break;
    }
    return FALSE;
}

static void CoopStep(u8 got)
{
    bool8 failed;

    switch (sA.state)
    {
    case ST_COOP_WAIT:
        if (got == M_COOP_JOIN)
        {
            ShowMessage(T_LINKING);
            sA.leader = TRUE;
            LinkBegin();
            sA.state = ST_COOP_LINK;
            break;
        }
        if (sA.menuGate)
        {
            if (!JOY_HELD(A_BUTTON | B_BUTTON))
                sA.menuGate = FALSE;
            break;
        }
        if (JOY_NEW(A_BUTTON))
        {
            /* Alone, as the battle would have started. */
            if (!IsFieldMessageBoxHidden())
                HideFieldMessageBox();
            if (sA.taskId != TASK_NONE)
                DestroyTask(sA.taskId);
            sA.taskId = TASK_NONE;
            sA.state = ST_IDLE;
            sA.coop = FALSE;
            CoopBattle_StartAlone();
        }
        break;
    case ST_COOP_FAILED:
        if (++sA.timer >= END_WAIT_FRAMES && JOY_NEW(A_BUTTON | B_BUTTON))
            CoopShowWaiting();
        break;
    case ST_COOP_JOIN:
        if (sA.peerLeft)
        {
            EndWith(T_LEFT);
        }
        else if (got == M_ACCEPT)
        {
            ShowMessage(T_LINKING);
            sA.leader = FALSE;
            LinkBegin();
            sA.state = ST_COOP_LINK;
        }
        else if (got == M_BUSY || got == M_CANCEL || got == M_DECLINE)
        {
            EndWith(T_BUSY);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            PlaySE(SE_SELECT);
            Send(M_CANCEL, 0);
            Finish();
        }
        break;
    case ST_COOP_LINK:
        if (sA.peerLeft || got == M_CANCEL)
        {
            sA.peerLeft = FALSE;
            CoopLinkFailed(T_LINK_FAILED);
            break;
        }
        if (LinkStep(&failed))
        {
            sA.state = ST_COOP_SETUP;
            sA.linkStep = 0;
            sA.timer = 0;
        }
        else if (failed)
        {
            CoopLinkFailed(T_LINK_FAILED);
        }
        break;
    case ST_COOP_SETUP:
        if (CoopSetupStep(&failed))
        {
            if (!IsFieldMessageBoxHidden())
                HideFieldMessageBox();
            if (sA.taskId != TASK_NONE)
                DestroyTask(sA.taskId);
            sA.taskId = TASK_NONE;
            sA.state = ST_COOP_BATTLE;
            gLocalLinkPlayerId = GetMultiplayerId();
            gFieldLinkPlayerCount = GetLinkPlayerCount();
            CtrLog_Write(CTR_LOG_GAME, "activity: co-op battle starts, player %u of %u", gLocalLinkPlayerId, gFieldLinkPlayerCount);
            if (sA.leader)
                CoopBattle_StartHost();
            else
                CoopBattle_StartHelper();
        }
        else if (failed)
        {
            CoopLinkFailed(T_LINK_FAILED);
        }
        break;
    }
}

/* 3ds_coop_battle.c: back from the battle, the link closed. */
void OverworldActivity_CoopLinkClosed(void)
{
    LinkAbandon();
}

/* 3ds_coop_battle.c: the battle's EXP given; the helper's script ends now
 * (won), or the white-out ends it. */
void OverworldActivity_CoopDone(bool8 release)
{
    sA.state = ST_IDLE;
    sA.coop = FALSE;
    sA.pending = 0;
    sA.taskId = TASK_NONE;
    if (release)
        ScriptContext_Enable();
}
