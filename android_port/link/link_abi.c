/*
 * The link layout: what two games must agree on to play together over local
 * wireless, as one table in the section ctr_link_abi. Compiled like a game
 * unit (the language's own headers), never linked into the game:
 * tools/gen_link_id.py reads the table from this object and makes the link ID
 * from it and the checkout's sources (android.mk, romfs/engine/build_id.bin).
 *
 * Every language of one checkout must have the same table (android_port/
 * tools/build.sh stops the build otherwise): then English, French, Italian,
 * German and Spanish games of the same build link with each other. What
 * differs between them is text - the game's and the port's - and the
 * graphics, fonts and sounds that carry it, which never go over the link as
 * anything but text in the game's shared Western character set.
 *
 * An entry for every structure the link exchanges as raw bytes (the GBA's
 * link code, record mixing, the Union Room, the Wireless Adapter's game
 * data, Mystery Gift, battles) and for the counts that size them or index
 * the data both games look up locally (species, moves, items, trainers).
 */
#include <stddef.h>
#include "global.h"
#include "battle.h"
#include "contest.h"
#include "daycare.h"
#include "link.h"
#include "link_rfu.h"
#include "mystery_gift.h"
#include "pokemon.h"
#include "trainer_card.h"
#include "constants/abilities.h"
#include "constants/easy_chat.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/opponents.h"
#include "constants/species.h"

struct LinkAbiEntry
{
    char tag[40];
    u32 value;
};

#define ENTRY(name, value) \
    __attribute__((used, section("ctr_link_abi"), aligned(4))) \
    static const struct LinkAbiEntry sEntry_##name = {#name, (u32)(value)}
#define SIZE(name, type) ENTRY(size_##name, sizeof(type))
#define OFFSET(name, type, field) ENTRY(offset_##name, offsetof(type, field))

ENTRY(pointer_bytes, sizeof(void *));

SIZE(Pokemon, struct Pokemon);
SIZE(BoxPokemon, struct BoxPokemon);
SIZE(BattlePokemon, struct BattlePokemon);
SIZE(LinkPlayer, struct LinkPlayer);
SIZE(LinkPlayerBlock, struct LinkPlayerBlock);
OFFSET(LinkPlayer_name, struct LinkPlayer, name);
OFFSET(LinkPlayer_language, struct LinkPlayer, language);
SIZE(TrainerCard, struct TrainerCard);
SIZE(Mail, struct Mail);
SIZE(SecretBase, struct SecretBase);
SIZE(TVShow, TVShow);
SIZE(PokeNews, PokeNews);
SIZE(OldMan, union OldMan);
SIZE(DewfordTrend, struct DewfordTrend);
SIZE(LilycoveLady, LilycoveLady);
SIZE(Apprentice, struct Apprentice);
SIZE(BattleTowerPokemon, struct BattleTowerPokemon);
SIZE(EmeraldBattleTowerRecord, struct EmeraldBattleTowerRecord);
SIZE(BattleTowerEReaderTrainer, struct BattleTowerEReaderTrainer);
SIZE(LinkBattleRecords, struct LinkBattleRecords);
SIZE(RecordMixingDaycareMail, struct RecordMixingDaycareMail);
SIZE(RecordMixingGift, struct RecordMixingGift);
SIZE(RfuGameData, struct RfuGameData);
SIZE(RfuGameCompatibilityData, struct RfuGameCompatibilityData);
SIZE(MysteryGiftLinkGameData, struct MysteryGiftLinkGameData);
SIZE(WonderCard, struct WonderCard);
SIZE(WonderNews, struct WonderNews);
SIZE(ContestPokemon, struct ContestPokemon);
SIZE(SaveBlock1, struct SaveBlock1);
SIZE(SaveBlock2, struct SaveBlock2);

ENTRY(BATTLE_BUFFER_LINK_SIZE, BATTLE_BUFFER_LINK_SIZE);
ENTRY(PARTY_SIZE, PARTY_SIZE);
ENTRY(PLAYER_NAME_LENGTH, PLAYER_NAME_LENGTH);
ENTRY(POKEMON_NAME_LENGTH, POKEMON_NAME_LENGTH);
ENTRY(NUM_SPECIES, NUM_SPECIES);
ENTRY(MOVES_COUNT, MOVES_COUNT);
ENTRY(ITEMS_COUNT, ITEMS_COUNT);
ENTRY(ABILITIES_COUNT, ABILITIES_COUNT);
ENTRY(TRAINERS_COUNT, TRAINERS_COUNT);
ENTRY(EC_NUM_GROUPS, EC_NUM_GROUPS);
