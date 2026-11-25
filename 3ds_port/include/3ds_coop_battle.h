#ifndef CTR_COOP_BATTLE_H
#define CTR_COOP_BATTLE_H

/*
 * Co-op battles (multiplayer mode, src/3ds_coop_battle.c): a player about
 * to battle a trainer waits for another player to walk up and join; the
 * two then fight the trainer side by side.
 *
 * The battle is the game's own link multi battle with AI foes, the one the
 * Battle Tower's link multis use (BATTLE_TYPE_TOWER_LINK_MULTI): the host
 * (the one the trainer stopped) leads the link and runs the battle and the
 * trainer's AI, the helper's game shows it and plays its side. Each brings
 * the first three POKéMON of their party. The trainer is a regular one: its
 * name, picture, texts, music and the place's background, not the
 * Frontier's or the Colosseum's. A single trainer's party is dealt over both
 * foe sides (its 1st, 3rd, 5th POKéMON on the left, the others on the
 * right) and shown as one trainer.
 *
 * EXP is not given in the battle: the host's battle only notes each foe that
 * faints and who fought it. Once the link is closed, each game gives its own
 * POKéMON their EXP, levels, moves and evolutions, as a battle would have,
 * on its own (no prompt of one player is ever answered on the other's game).
 *
 * For game translation units (after global.h).
 */

/* A co-op battle is set up or under way on this game (either side). Only
 * with a link battle's type: a stale one (cut off) never passes for it. */
extern bool8 gCoopBattle;
#define COOP_BATTLE() (gCoopBattle && (gBattleTypeFlags & BATTLE_TYPE_LINK))

/* This game runs the co-op battle (the host). */
bool8 CoopBattle_IsHost(void);
/* The foe is one trainer (its party dealt over both sides), not two. */
bool8 CoopBattle_OneFoe(void);
/* The battle type the trainer battle had alone (TRAINER, DOUBLE, TWO_OPPONENTS). */
u32 CoopBattle_VanillaFlags(void);

/* battle_setup.c: BattleSetup_StartTrainerBattle / _StartRematchBattle.
 * TRUE: held, this player waits for another to join (the battle starts
 * later, alone or together). */
bool8 CoopBattle_InterceptTrainerBattle(bool8 rematch);
/* battle_setup.c: the start, past the interception. */
bool8 CoopBattle_Bypass(void);

/* battle_main.c, CB2_InitBattleInternal (host): the trainer's party made
 * (as a trainer battle alone makes it), then dealt over both sides. */
void CoopBattle_MakeEnemyParty(void);
/* battle_main.c: the place's battle background (the host's on both games). */
u8 CoopBattle_Environment(u8 local);
/* battle_main.c, CB2_HandleStartMultiPartnerBattle: the foes' "link
 * players" as the VS screen and the multi battle name them. */
void CoopBattle_NameFoes(void);
/* battle_controllers.c, InitLinkBtlControllers: the foes' first POKéMON. */
void CoopBattle_SetFoePartyIndexes(void);

/* battle_script_commands.c, getexp (host): a foe fainted. */
void CoopBattle_RecordFaint(u8 battler);
/* battle_script_commands.c, getmoneyreward (host): the prize. */
void CoopBattle_RecordMoney(u32 money);

/* The trainer picture of a foe battler (both games' foe controllers). */
u16 CoopBattle_FoeTrainerPic(u8 battler);

/* gMain.savedCallback of both games' co-op battle: the link closed, the
 * parties put back, then the field and the battle's EXP. */
void CB2_CoopBattle_End(void);

/* For src/3ds_overworld_activity.c. */
bool8 CoopBattle_FirstThreeCanFight(void);
void CoopBattle_BuildSetup(bool8 host);
const void *CoopBattle_SetupBlock(u32 index, u16 *size);
bool8 CoopBattle_TakeSetupBlock(u32 index, const void *data, u16 size);
#define COOP_SETUP_BLOCKS 3
void CoopBattle_StartHost(void);
void CoopBattle_StartHelper(void);
/* The trainer battle as it was, alone (the host chose not to wait). */
void CoopBattle_StartAlone(void);
bool8 CoopBattle_Running(void);
/* A co-op battle cut off (link error, reset), back on the field: TRUE, and
 * it is forgotten. */
bool8 CoopBattle_ForgetIfCutOff(void);

#endif
