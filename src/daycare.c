#include "global.h"
#include "malloc.h"
#include "pokemon.h"
#include "battle.h"
#include "daycare.h"
#include "string_util.h"
#include "caps.h"
#include "mail.h"
#include "pokemon_storage_system.h"
#include "event_data.h"
#include "random.h"
#include "main.h"
#include "egg_hatch.h"
#include "text.h"
#include "menu.h"
#include "international_string_util.h"
#include "script.h"
#include "strings.h"
#include "task.h"
#include "window.h"
#include "party_menu.h"
#include "list_menu.h"
#include "script_menu.h"
#include "overworld.h"
#include "item.h"
#include "constants/event_objects.h"
#include "constants/vars.h"
#include "regions.h"
#include "constants/form_change_types.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/region_map_sections.h"

#define IS_DITTO(species) (gSpeciesInfo[species].eggGroups[0] == EGG_GROUP_DITTO || gSpeciesInfo[species].eggGroups[1] == EGG_GROUP_DITTO)

static void SetInitialEggData(struct Pokemon *mon, u16 species, struct DayCare *daycare);

// Active ranch slot index, set by scripts via RanchSetActiveSlot special
EWRAM_DATA u8 gRanchActiveSlot = 0;
static void DaycarePrintMonInfo(u8 windowId, u32 daycareSlotId, u8 y);
static u8 ModifyBreedingScoreForOvalCharm(u8 score);
static u16 GetEggSpecies(u16 species);

// RAM buffers used to assist with BuildEggMoveset()
EWRAM_DATA static u16 sHatchedEggLevelUpMoves[EGG_LVL_UP_MOVES_ARRAY_COUNT] = {0};
EWRAM_DATA static u16 sHatchedEggFatherMoves[MAX_MON_MOVES] = {0};
EWRAM_DATA static u16 sHatchedEggFinalMoves[MAX_MON_MOVES] = {0};
EWRAM_DATA static u16 sHatchedEggEggMoves[EGG_MOVES_ARRAY_COUNT] = {0};
EWRAM_DATA static u16 sHatchedEggMotherMoves[MAX_MON_MOVES] = {0};

static const struct WindowTemplate sDaycareLevelMenuWindowTemplate =
{
    .bg = 0,
    .tilemapLeft = 15,
    .tilemapTop = 1,
    .width = 14,
    .height = 6,
    .paletteNum = 15,
    .baseBlock = 8
};

// Indices here are assigned by Task_HandleDaycareLevelMenuInput to VAR_RESULT,
// which is copied to VAR_0x8004 and used as an index for GetDaycareCost
static const struct ListMenuItem sLevelMenuItems[] =
{
    {gText_ExpandedPlaceholder_Empty, 0},
    {gText_ExpandedPlaceholder_Empty, 1},
    {gText_Exit, DAYCARE_LEVEL_MENU_EXIT}
};

static const struct ListMenuTemplate sDaycareListMenuLevelTemplate =
{
    .items = sLevelMenuItems,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .itemPrintFunc = DaycarePrintMonInfo,
    .totalItems = 3,
    .maxShowed = 3,
    .windowId = 0,
    .header_X = 0,
    .item_X = 8,
    .cursor_X = 0,
    .upText_Y = 1,
    .cursorPal = 2,
    .fillValue = 1,
    .cursorShadowPal = 3,
    .lettersSpacing = 1,
    .itemVerticalPadding = 0,
    .scrollMultiple = LIST_NO_MULTIPLE_SCROLL,
    .fontId = FONT_NORMAL,
    .cursorKind = CURSOR_BLACK_ARROW
};

static const struct {
  u16 currSpecies;
  u16 item;
  u16 babySpecies;
} sIncenseBabyTable[] =
{
    // Regular offspring,   Item,              Incense Offspring
    { SPECIES_WOBBUFFET,    ITEM_LAX_INCENSE,  SPECIES_WYNAUT },
    { SPECIES_MARILL,       ITEM_SEA_INCENSE,  SPECIES_AZURILL },
    { SPECIES_SNORLAX,      ITEM_FULL_INCENSE, SPECIES_MUNCHLAX },
    { SPECIES_CHANSEY,      ITEM_LUCK_INCENSE, SPECIES_HAPPINY },
    { SPECIES_MR_MIME,      ITEM_ODD_INCENSE,  SPECIES_MIME_JR },
    { SPECIES_CHIMECHO,     ITEM_PURE_INCENSE, SPECIES_CHINGLING },
    { SPECIES_SUDOWOODO,    ITEM_ROCK_INCENSE, SPECIES_BONSLY },
    { SPECIES_ROSELIA,      ITEM_ROSE_INCENSE, SPECIES_BUDEW },
    { SPECIES_MANTINE,      ITEM_WAVE_INCENSE, SPECIES_MANTYKE },
};

static const u8 *const sCompatibilityMessages[] =
{
    gDaycareText_GetAlongVeryWell,
    gDaycareText_GetAlong,
    gDaycareText_DontLikeOther,
    gDaycareText_PlayOther
};

static const u8 sJapaneseEggNickname[] = _("タマゴ"); // "tamago" ("egg" in Japanese)

u8 *GetMonNicknameVanilla(struct Pokemon *mon, u8 *dest)
{
    u8 nickname[POKEMON_NAME_BUFFER_SIZE];
    GetMonData(mon, MON_DATA_NICKNAME, nickname);
    return StringCopyN(dest, nickname, VANILLA_POKEMON_NAME_LENGTH);
}

u8 *GetBoxMonNickname(struct BoxPokemon *mon, u8 *dest)
{
    u8 nickname[POKEMON_NAME_BUFFER_SIZE];
    GetBoxMonData(mon, MON_DATA_NICKNAME, nickname);
    return StringCopy_Nickname(dest, nickname);
}

u8 CountPokemonInDaycare(struct DayCare *daycare)
{
    u8 i, count;
    count = 0;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        if (GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SPECIES) != 0)
            count++;
    }

    return count;
}

void InitDaycareMailRecordMixing(struct DayCare *daycare, struct RecordMixingDaycareMail *mixMail)
{
    u8 i;
    u8 numDaycareMons = 0;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        if (GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SPECIES) != SPECIES_NONE)
        {
            numDaycareMons++;
            if (GetBoxMonData(&daycare->mons[i].mon, MON_DATA_HELD_ITEM) == ITEM_NONE)
                mixMail->cantHoldItem[i] = FALSE;
            else
                mixMail->cantHoldItem[i] = TRUE;
        }
        else
        {
            // Daycare slot empty
            mixMail->cantHoldItem[i] = TRUE;
        }
    }

    mixMail->numDaycareMons = numDaycareMons;
}

s8 Daycare_FindEmptySpot(struct DayCare *daycare)
{
    u8 i;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        if (GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SPECIES) == SPECIES_NONE)
            return i;
    }

    return -1;
}

static void ClearHatchedEggMoves(void)
{
    u16 i;

    for (i = 0; i < EGG_MOVES_ARRAY_COUNT; i++)
        sHatchedEggEggMoves[i] = MOVE_NONE;
}

static void TransferEggMoves(void)
{
    u32 i, j, k, l;
    u16 numEggMoves;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        u16 moveLearnerSpecies = GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[i].mon, MON_DATA_SPECIES);
        u16 eggSpecies = GetEggSpecies(moveLearnerSpecies);

        if (!GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[i].mon, MON_DATA_SANITY_HAS_SPECIES))
            continue;

        // Prevent non-baby species from learning incense baby egg moves
        if (P_INCENSE_BREEDING < GEN_9 && eggSpecies != moveLearnerSpecies)
        {
            for (j = 0; j < ARRAY_COUNT(sIncenseBabyTable); j++)
            {
                if (sIncenseBabyTable[j].babySpecies == eggSpecies)
                {
                    eggSpecies = sIncenseBabyTable[j].currSpecies;
                    break;
                }
            }
        }

        ClearHatchedEggMoves();
        numEggMoves = GetEggMovesBySpecies(eggSpecies, sHatchedEggEggMoves);
        for (j = 0; j < numEggMoves; j++)
        {
            // Go through other Daycare mons
            for (k = 0; k < DAYCARE_MON_COUNT; k++)
            {
                u16 moveTeacherSpecies = GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[k].mon, MON_DATA_SPECIES);

                if (k == i || !GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[k].mon, MON_DATA_SANITY_HAS_SPECIES))
                    continue;

                // Check if you can inherit from them
                if (GET_BASE_SPECIES_ID(moveTeacherSpecies) != GET_BASE_SPECIES_ID(moveLearnerSpecies)
                    && (P_EGG_MOVE_TRANSFER < GEN_9 || GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[i].mon, MON_DATA_HELD_ITEM) != ITEM_MIRROR_HERB)
                )
                    continue;

                for (l = 0; l < MAX_MON_MOVES; l++)
                {
                    if (GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[k].mon, MON_DATA_MOVE1 + l) != sHatchedEggEggMoves[j])
                        continue;

                    if (GiveMoveToBoxMon(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[i].mon, sHatchedEggEggMoves[j]) == MON_HAS_MAX_MOVES)
                        break;
                }
            }
        }
    }
}

void StorePokemonInDaycare(struct Pokemon *mon, struct DaycareMon *daycareMon)
{

    u32 newSpecies = GetFormChangeTargetSpecies(mon, FORM_CHANGE_DEPOSIT, 0);
    if (newSpecies != GetMonData(mon, MON_DATA_SPECIES))
    {
        SetMonData(mon, MON_DATA_SPECIES, &newSpecies);
        CalculateMonStats(mon);
    }

    daycareMon->mon = mon->box;
    daycareMon->steps = 0;
    ZeroMonData(mon);
    CompactPartySlots();
    CalculatePlayerPartyCount();

    if (P_EGG_MOVE_TRANSFER >= GEN_8)
        TransferEggMoves();
}

static void StorePokemonInEmptyDaycareSlot(struct Pokemon *mon, struct DayCare *daycare)
{
    s8 slotId = Daycare_FindEmptySpot(daycare);
    StorePokemonInDaycare(mon, &daycare->mons[slotId]);
}

void StoreSelectedPokemonInDaycare(void)
{
    u8 monId = GetCursorSelectionMonId();
    StorePokemonInEmptyDaycareSlot(&gPlayerParty[monId], &gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
}

// Shifts the second ranch Pokémon slot into the first slot.
static void ShiftDaycareSlots(struct DayCare *daycare)
{
    // This condition is only satisfied when the player takes out the first Pokémon from the pen.
    if (GetBoxMonData(&daycare->mons[1].mon, MON_DATA_SPECIES) != SPECIES_NONE
        && GetBoxMonData(&daycare->mons[0].mon, MON_DATA_SPECIES) == SPECIES_NONE)
    {
        daycare->mons[0].mon = daycare->mons[1].mon;
        ZeroBoxMonData(&daycare->mons[1].mon);

        daycare->mons[0].steps = daycare->mons[1].steps;
        daycare->mons[1].steps = 0;
    }
}

static void ApplyDaycareExperience(struct Pokemon *mon)
{
    s32 i;
    bool8 firstMove;
    u16 learnedMove;

    for (i = 0; i < MAX_LEVEL; i++)
    {
        // Add the mon's gained daycare experience level by level until it can't level up anymore.
        if (TryIncrementMonLevel(mon))
        {
            // Teach the mon new moves it learned while in the daycare.
            firstMove = TRUE;
            while ((learnedMove = MonTryLearningNewMove(mon, firstMove)) != 0)
            {
                firstMove = FALSE;
                if (learnedMove == MON_HAS_MAX_MOVES)
                    DeleteFirstMoveAndGiveMoveToMon(mon, gMoveToLearn);
            }
        }
        else
        {
            break;
        }
    }

    // Re-calculate the mons stats at its new level.
    CalculateMonStats(mon);
}

static u32 GetExpAtLevelCap(struct Pokemon *mon)
{
    return gExperienceTables[gSpeciesInfo[GetMonData(mon, MON_DATA_SPECIES)].growthRate][GetCurrentLevelCap()];
}

static u16 TakeSelectedPokemonFromDaycare(struct DaycareMon *daycareMon)
{
    u32 species;
    u32 newSpecies;
    u32 experience;
    struct Pokemon pokemon;

    GetBoxMonNickname(&daycareMon->mon, gStringVar1);
    species = GetBoxMonData(&daycareMon->mon, MON_DATA_SPECIES);
    BoxMonToMon(&daycareMon->mon, &pokemon);

    newSpecies = GetFormChangeTargetSpecies(&pokemon, FORM_CHANGE_WITHDRAW, 0);
    if (newSpecies != species)
    {
        SetMonData(&pokemon, MON_DATA_SPECIES, &newSpecies);
        CalculateMonStats(&pokemon);
        species = newSpecies;
    }

    if (GetMonData(&pokemon, MON_DATA_LEVEL) < GetCurrentLevelCap())
    {
        experience = GetMonData(&pokemon, MON_DATA_EXP) + daycareMon->steps;
        u32 maxExp = GetExpAtLevelCap(&pokemon);
        if (experience > maxExp)
            experience = maxExp;
        SetMonData(&pokemon, MON_DATA_EXP, &experience);
        ApplyDaycareExperience(&pokemon);
    }

    gPlayerParty[PARTY_SIZE - 1] = pokemon;

    ZeroBoxMonData(&daycareMon->mon);
    daycareMon->steps = 0;
    CompactPartySlots();
    CalculatePlayerPartyCount();
    return species;
}

static u16 TakeSelectedPokemonMonFromDaycareShiftSlots(struct DayCare *daycare, u8 slotId)
{
    u16 species = TakeSelectedPokemonFromDaycare(&daycare->mons[slotId]);
    ShiftDaycareSlots(daycare);
    return species;
}

u16 TakePokemonFromDaycare(void)
{
    return TakeSelectedPokemonMonFromDaycareShiftSlots(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot], gSpecialVar_0x8004);
}

static u8 GetLevelAfterDaycareSteps(struct BoxPokemon *mon, u32 steps)
{
    struct BoxPokemon tempMon = *mon;

    u32 experience = GetBoxMonData(mon, MON_DATA_EXP) + steps;
    SetBoxMonData(&tempMon, MON_DATA_EXP,  &experience);
    return GetLevelFromBoxMonExp(&tempMon);
}

static u8 GetNumLevelsGainedFromSteps(struct DaycareMon *daycareMon)
{
    u8 levelBefore;
    u8 levelAfter;

    levelBefore = GetLevelFromBoxMonExp(&daycareMon->mon);
    levelAfter = GetLevelAfterDaycareSteps(&daycareMon->mon, daycareMon->steps);
    if (levelAfter > GetCurrentLevelCap())
        levelAfter = GetCurrentLevelCap();
    return levelAfter - levelBefore;
}

static u8 GetNumLevelsGainedForDaycareMon(struct DaycareMon *daycareMon)
{
    u8 numLevelsGained = GetNumLevelsGainedFromSteps(daycareMon);
    ConvertIntToDecimalStringN(gStringVar2, numLevelsGained, STR_CONV_MODE_LEFT_ALIGN, 2);
    GetBoxMonNickname(&daycareMon->mon, gStringVar1);
    return numLevelsGained;
}

static u32 GetDaycareCostForSelectedMon(struct DaycareMon *daycareMon)
{
    u32 cost;

    u8 numLevelsGained = GetNumLevelsGainedFromSteps(daycareMon);
    GetBoxMonNickname(&daycareMon->mon, gStringVar1);
    cost = 100 * numLevelsGained;
    ConvertIntToDecimalStringN(gStringVar2, cost, STR_CONV_MODE_LEFT_ALIGN, 5);
    return cost;
}

static u16 GetDaycareCostForMon(struct DayCare *daycare, u8 slotId)
{
    return GetDaycareCostForSelectedMon(&daycare->mons[slotId]);
}

void GetDaycareCost(void)
{
    gSpecialVar_0x8005 = GetDaycareCostForMon(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot], gSpecialVar_0x8004);
}

static void UNUSED Debug_AddDaycareSteps(u16 numSteps)
{
    gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[0].steps += numSteps;
    gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[1].steps += numSteps;
}

u8 GetNumLevelsGainedFromDaycare(void)
{
    if (GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[gSpecialVar_0x8004].mon, MON_DATA_SPECIES) != 0)
        return GetNumLevelsGainedForDaycareMon(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].mons[gSpecialVar_0x8004]);

    return 0;
}

static void ClearDaycareMon(struct DaycareMon *daycareMon)
{
    ZeroBoxMonData(&daycareMon->mon);
    daycareMon->steps = 0;
}

static void UNUSED ClearAllDaycareData(struct DayCare *daycare)
{
    u8 i;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
        ClearDaycareMon(&daycare->mons[i]);

    daycare->offspringPersonality = 0;
    daycare->stepCounter = 0;
}

// Determines what the species of an Egg would be based on the given species.
// It determines this by working backwards through the evolution chain of the
// given species.
static u16 GetEggSpecies(u16 species)
{
    int i, j, k;
    bool8 found;

    // Working backwards up to 5 times seems arbitrary, since the maximum number
    // of times would only be 3 for 3-stage evolutions.
    for (i = 0; i < 5; i++)
    {
        found = FALSE;
        for (j = 1; j < NUM_SPECIES; j++)
        {
            if (!IsSpeciesEnabled(j))
                continue;
            const struct Evolution *evolutions = GetSpeciesEvolutions(j);
            if (evolutions == NULL)
                continue;
            for (k = 0; evolutions[k].method != EVOLUTIONS_END; k++)
            {
                if (SanitizeSpeciesId(evolutions[k].targetSpecies) == species)
                {
                    species = j;
                    found = TRUE;
                    break;
                }
            }

            if (found)
                break;
        }

        if (j == NUM_SPECIES)
            break;
    }

    return species;
}

static s32 GetParentToInheritNature(struct DayCare *daycare)
{
    u32 i;
    u8 numWithEverstone = 0;
    s32 slot = -1;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        if (GetItemHoldEffect(GetBoxMonData(&daycare->mons[i].mon, MON_DATA_HELD_ITEM)) == HOLD_EFFECT_PREVENT_EVOLVE
            && (P_NATURE_INHERITANCE != GEN_3 || GetBoxMonGender(&daycare->mons[i].mon) == MON_FEMALE || IS_DITTO(GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SPECIES))))
        {
            slot = i;
            numWithEverstone++;
        }
    }

    if (numWithEverstone >= DAYCARE_MON_COUNT)
        return Random() & 1;

    if (P_NATURE_INHERITANCE > GEN_4)
        return slot;

    return Random() & 1 ? slot : -1;
}

static void _TriggerPendingDaycareEgg(struct DayCare *daycare)
{
    s32 parent;
    s32 natureTries = 0;
    rng_value_t personalityRand;

    personalityRand = LocalRandomSeed(gMain.vblankCounter2);
    parent = GetParentToInheritNature(daycare);

    // don't inherit nature
    if (parent < 0)
    {
        daycare->offspringPersonality = (LocalRandom(&personalityRand) << 16) | ((Random() % 0xfffe) + 1);
    }
    // inherit nature
    else
    {
        u8 wantedNature = GetNatureFromPersonality(GetBoxMonData(&daycare->mons[parent].mon, MON_DATA_PERSONALITY, NULL));
        u32 personality;

        do
        {
            personality = (LocalRandom(&personalityRand) << 16) | (Random());
            if (wantedNature == GetNatureFromPersonality(personality) && personality != 0)
                break; // found a personality with the same nature

            natureTries++;
        } while (natureTries <= 2400);

        daycare->offspringPersonality = personality;
    }

    FlagSet(FLAG_PENDING_RANCH_EGG_START + gRanchActiveSlot);
}

// Functionally unused
static void _TriggerPendingDaycareMaleEgg(struct DayCare *daycare)
{
    daycare->offspringPersonality = (Random()) | (EGG_GENDER_MALE);
    FlagSet(FLAG_PENDING_RANCH_EGG_START + gRanchActiveSlot);
}

void TriggerPendingDaycareEgg(void)
{
    _TriggerPendingDaycareEgg(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
}

static void UNUSED TriggerPendingDaycareMaleEgg(void)
{
    _TriggerPendingDaycareMaleEgg(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
}

static void InheritIVs(struct Pokemon *egg, struct DayCare *daycare)
{
    u16 motherItem = GetBoxMonData(&daycare->mons[0].mon, MON_DATA_HELD_ITEM);
    u16 fatherItem = GetBoxMonData(&daycare->mons[1].mon, MON_DATA_HELD_ITEM);
    u8 i, start;
    u8 selectedIvs[5];
    u8 availableIVs[NUM_STATS];
    u8 whichParents[5];
    u8 iv;
    u8 howManyIVs = 3;

    if (motherItem == ITEM_DESTINY_KNOT || fatherItem == ITEM_DESTINY_KNOT)
        howManyIVs = 5;

    // Initialize a list of IV indices.
    for (i = 0; i < NUM_STATS; i++)
    {
        availableIVs[i] = i;
    }

    start = 0;
    if (GetItemHoldEffect(motherItem) == HOLD_EFFECT_POWER_ITEM &&
        GetItemHoldEffect(fatherItem) == HOLD_EFFECT_POWER_ITEM)
    {
        whichParents[0] = Random() % DAYCARE_MON_COUNT;
        selectedIvs[0] = GetItemSecondaryId(
            GetBoxMonData(&daycare->mons[whichParents[0]].mon, MON_DATA_HELD_ITEM));
        RemoveIVIndexFromList(availableIVs, selectedIvs[0]);
        start++;
    }
    else if (GetItemHoldEffect(motherItem) == HOLD_EFFECT_POWER_ITEM)
    {
        whichParents[0] = 0;
        selectedIvs[0] = GetItemSecondaryId(motherItem);
        RemoveIVIndexFromList(availableIVs, selectedIvs[0]);
        start++;
    }
    else if (GetItemHoldEffect(fatherItem) == HOLD_EFFECT_POWER_ITEM)
    {
        whichParents[0] = 1;
        selectedIvs[0] = GetItemSecondaryId(fatherItem);
        RemoveIVIndexFromList(availableIVs, selectedIvs[0]);
        start++;
    }

    // Select which IVs that will be inherited.
    for (i = start; i < howManyIVs; i++)
    {
        // Randomly pick an IV from the available list and stop from being chosen again.
        // BUG: Instead of removing the IV that was just picked, this
        // removes position 0 (HP) then position 1 (DEF), then position 2. This is why HP and DEF
        // have a lower chance to be inherited in Emerald and why the IV picked for inheritance can
        // be repeated. Amusingly, FRLG and RS also got this wrong. They remove selectedIvs[i], which
        // is not an index! This means that it can sometimes remove the wrong stat.
        #ifndef BUGFIX
        selectedIvs[i] = availableIVs[Random() % (NUM_STATS - i)];
        RemoveIVIndexFromList(availableIVs, i);
        #else
        u8 index = Random() % (NUM_STATS - i);
        selectedIvs[i] = availableIVs[index];
        RemoveIVIndexFromList(availableIVs, index);
        #endif
    }

    // Determine which parent each of the selected IVs should inherit from.
    for (i = start; i < howManyIVs; i++)
    {
        whichParents[i] = Random() % DAYCARE_MON_COUNT;
    }

    // Set each of inherited IVs on the egg mon.
    for (i = 0; i < howManyIVs; i++)
    {
        switch (selectedIvs[i])
        {
            case 0:
                iv = GetBoxMonData(&daycare->mons[whichParents[i]].mon, MON_DATA_HP_IV);
                SetMonData(egg, MON_DATA_HP_IV, &iv);
                break;
            case 1:
                iv = GetBoxMonData(&daycare->mons[whichParents[i]].mon, MON_DATA_ATK_IV);
                SetMonData(egg, MON_DATA_ATK_IV, &iv);
                break;
            case 2:
                iv = GetBoxMonData(&daycare->mons[whichParents[i]].mon, MON_DATA_DEF_IV);
                SetMonData(egg, MON_DATA_DEF_IV, &iv);
                break;
            case 3:
                iv = GetBoxMonData(&daycare->mons[whichParents[i]].mon, MON_DATA_SPEED_IV);
                SetMonData(egg, MON_DATA_SPEED_IV, &iv);
                break;
            case 4:
                iv = GetBoxMonData(&daycare->mons[whichParents[i]].mon, MON_DATA_SPATK_IV);
                SetMonData(egg, MON_DATA_SPATK_IV, &iv);
                break;
            case 5:
                iv = GetBoxMonData(&daycare->mons[whichParents[i]].mon, MON_DATA_SPDEF_IV);
                SetMonData(egg, MON_DATA_SPDEF_IV, &iv);
                break;
        }
    }
}

static void InheritPokeball(struct Pokemon *egg, struct BoxPokemon *father, struct BoxPokemon *mother)
{
    enum PokeBall inheritBall = BALL_POKE;
    enum PokeBall fatherBall = GetBoxMonData(father, MON_DATA_POKEBALL);
    enum PokeBall motherBall = GetBoxMonData(mother, MON_DATA_POKEBALL);
    u16 fatherSpecies = GetBoxMonData(father, MON_DATA_SPECIES);
    u16 motherSpecies = GetBoxMonData(mother, MON_DATA_SPECIES);

    if (fatherBall == BALL_MASTER || fatherBall == BALL_CHERISH || fatherBall == BALL_STRANGE)
        fatherBall = BALL_POKE;

    if (motherBall == BALL_MASTER || motherBall == BALL_CHERISH || motherBall == BALL_STRANGE)
        motherBall = BALL_POKE;

    if (P_BALL_INHERITING >= GEN_7)
    {
        if (GET_BASE_SPECIES_ID(fatherSpecies) == GET_BASE_SPECIES_ID(motherSpecies))
            inheritBall = (Random() % 2 == 0 ? motherBall : fatherBall);
        else if (motherSpecies != SPECIES_DITTO)
            inheritBall = motherBall;
        else
            inheritBall = fatherBall;
    }
    else if (P_BALL_INHERITING == GEN_6)
    {
        inheritBall = motherBall;
    }
    SetMonData(egg, MON_DATA_POKEBALL, &inheritBall);
}

static void InheritAbility(struct Pokemon *egg, struct BoxPokemon *father, struct BoxPokemon *mother)
{
    enum Ability fatherAbility = GetBoxMonData(father, MON_DATA_ABILITY_NUM);
    enum Ability motherAbility = GetBoxMonData(mother, MON_DATA_ABILITY_NUM);
    u16 motherSpecies = GetBoxMonData(mother, MON_DATA_SPECIES);
    enum Ability inheritAbility = motherAbility;

    if (motherSpecies == SPECIES_DITTO)
    {
        if (P_ABILITY_INHERITANCE >= GEN_6)
            inheritAbility = fatherAbility;
        else
            return;
    }

    if (inheritAbility < 2 && (Random() % 10 < 8))
    {
        SetMonData(egg, MON_DATA_ABILITY_NUM, &inheritAbility);
    }
    else if (Random() % 10 < (P_ABILITY_INHERITANCE >= GEN_6 ? 6 : 8))
    {
        // Hidden Abilities have a different chance of being passed down
        SetMonData(egg, MON_DATA_ABILITY_NUM, &inheritAbility);
    }
}

// Counts the number of egg moves a Pokémon learns and stores the moves in
// the given array.
u8 GetEggMoves(struct Pokemon *pokemon, u16 *eggMoves)
{
    u16 numEggMoves;
    u16 species;
    u32 i;
    const u16 *eggMoveLearnset;

    numEggMoves = 0;
    species = GetMonData(pokemon, MON_DATA_SPECIES);
    eggMoveLearnset = GetSpeciesEggMoves(species);

    for (i = 0; eggMoveLearnset[i] != MOVE_UNAVAILABLE; i++)
    {
        eggMoves[i] = eggMoveLearnset[i];
        numEggMoves++;
    }

    return numEggMoves;
}

u8 GetEggMovesBySpecies(u16 species, u16 *eggMoves)
{
    u16 numEggMoves;
    const u16 *eggMoveLearnset;
    u32 i;

    numEggMoves = 0;
    eggMoveLearnset = GetSpeciesEggMoves(species);

    for (i = 0; eggMoveLearnset[i] != MOVE_UNAVAILABLE; i++)
    {
        eggMoves[i] = eggMoveLearnset[i];
        numEggMoves++;
    }

    return numEggMoves;
}

bool8 SpeciesCanLearnEggMove(u16 species, u16 move) //Move search PokedexPlus HGSS_Ui
{
    u32 i;
    const u16 *eggMoveLearnset = GetSpeciesEggMoves(species);

    for (i = 0; eggMoveLearnset[i] != MOVE_UNAVAILABLE; i++)
    {
        if (eggMoveLearnset[i] == move)
            return TRUE;
    }

    return FALSE;
}

static void BuildEggMoveset(struct Pokemon *egg, struct BoxPokemon *father, struct BoxPokemon *mother)
{
    u16 numSharedParentMoves;
    u32 numLevelUpMoves;
    u16 numEggMoves;
    u16 i, j;

    numSharedParentMoves = 0;
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        sHatchedEggMotherMoves[i] = MOVE_NONE;
        sHatchedEggFatherMoves[i] = MOVE_NONE;
        sHatchedEggFinalMoves[i] = MOVE_NONE;
    }
    ClearHatchedEggMoves();
    for (i = 0; i < EGG_LVL_UP_MOVES_ARRAY_COUNT; i++)
        sHatchedEggLevelUpMoves[i] = MOVE_NONE;

    numLevelUpMoves = GetLevelUpMovesBySpecies(GetMonData(egg, MON_DATA_SPECIES), sHatchedEggLevelUpMoves);
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        sHatchedEggFatherMoves[i] = GetBoxMonData(father, MON_DATA_MOVE1 + i);
        sHatchedEggMotherMoves[i] = GetBoxMonData(mother, MON_DATA_MOVE1 + i);
    }

    numEggMoves = GetEggMoves(egg, sHatchedEggEggMoves);

    if (P_MOTHER_EGG_MOVE_INHERITANCE >= GEN_6)
    {
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            if (sHatchedEggMotherMoves[i] != MOVE_NONE)
            {
                for (j = 0; j < numEggMoves; j++)
                {
                    if (sHatchedEggMotherMoves[i] == sHatchedEggEggMoves[j])
                    {
                        if (GiveMoveToMon(egg, sHatchedEggMotherMoves[i]) == MON_HAS_MAX_MOVES)
                            DeleteFirstMoveAndGiveMoveToMon(egg, sHatchedEggMotherMoves[i]);
                        break;
                    }
                }
            }
            else
            {
                break;
            }
        }
    }

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (sHatchedEggFatherMoves[i] != MOVE_NONE)
        {
            for (j = 0; j < numEggMoves; j++)
            {
                if (sHatchedEggFatherMoves[i] == sHatchedEggEggMoves[j])
                {
                    if (GiveMoveToMon(egg, sHatchedEggFatherMoves[i]) == MON_HAS_MAX_MOVES)
                        DeleteFirstMoveAndGiveMoveToMon(egg, sHatchedEggFatherMoves[i]);
                    break;
                }
            }
        }
        else
        {
            break;
        }
    }

    if (P_TM_INHERITANCE < GEN_6)
    {
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            if (sHatchedEggFatherMoves[i] != MOVE_NONE)
            {
                for (j = 0; j < NUM_ALL_MACHINES; j++)
                {
                    u16 moveId = GetTMHMMoveId(j + 1);
                    if (sHatchedEggFatherMoves[i] == moveId && CanLearnTeachableMove(GetMonData(egg, MON_DATA_SPECIES_OR_EGG), moveId))
                    {
                        if (GiveMoveToMon(egg, sHatchedEggFatherMoves[i]) == MON_HAS_MAX_MOVES)
                            DeleteFirstMoveAndGiveMoveToMon(egg, sHatchedEggFatherMoves[i]);
                    }
                }
            }
        }
    }

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (sHatchedEggFatherMoves[i] == MOVE_NONE)
            break;
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            if (sHatchedEggFatherMoves[i] == sHatchedEggMotherMoves[j] && sHatchedEggFatherMoves[i] != MOVE_NONE)
                sHatchedEggFinalMoves[numSharedParentMoves++] = sHatchedEggFatherMoves[i];
        }
    }

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (sHatchedEggFinalMoves[i] == MOVE_NONE)
            break;
        for (j = 0; j < numLevelUpMoves; j++)
        {
            if (sHatchedEggLevelUpMoves[j] != MOVE_NONE && sHatchedEggFinalMoves[i] == sHatchedEggLevelUpMoves[j])
            {
                if (GiveMoveToMon(egg, sHatchedEggFinalMoves[i]) == MON_HAS_MAX_MOVES)
                    DeleteFirstMoveAndGiveMoveToMon(egg, sHatchedEggFinalMoves[i]);
                break;
            }
        }
    }
}

static void RemoveEggFromDayCare(struct DayCare *daycare)
{
    daycare->offspringPersonality = 0;
    daycare->stepCounter = 0;
}

void RejectEggFromDayCare(void)
{
    RemoveEggFromDayCare(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
    FlagClear(FLAG_PENDING_RANCH_EGG_START + gRanchActiveSlot);
}

static void AlterEggSpeciesWithIncenseItem(u16 *species, struct DayCare *daycare)
{
    u32 i;
    u16 motherItem, fatherItem;
    motherItem = GetBoxMonData(&daycare->mons[0].mon, MON_DATA_HELD_ITEM);
    fatherItem = GetBoxMonData(&daycare->mons[1].mon, MON_DATA_HELD_ITEM);

    for (i = 0; i < ARRAY_COUNT(sIncenseBabyTable); i++)
    {
        if (sIncenseBabyTable[i].babySpecies == *species && motherItem != sIncenseBabyTable[i].item && fatherItem != sIncenseBabyTable[i].item)
        {
            *species = sIncenseBabyTable[i].currSpecies;
            break;
        }
    }
}

static const struct {
  u16 offspring;
  u16 item;
  u16 move;
} sBreedingSpecialMoveItemTable[] =
{
    // Offspring,    Item,            Move
    { SPECIES_PICHU, ITEM_LIGHT_BALL, MOVE_VOLT_TACKLE },
};

#if P_BREEDING_MUTATIONS == TRUE
// Breeding Mutation Table
// When a mutation roll succeeds (1 in P_BREEDING_MUTATION_CHANCE), the egg species
// is looked up here using both parents' base egg species.
// If a match is found, the egg becomes 'mutatedSpecies' instead.
static const struct {
    u16 motherBaseSpecies;   // Base egg species of the mother
    u16 fatherBaseSpecies;   // Base egg species of the father
    u16 mutatedSpecies;      // The mutated offspring species
} sBreedingMutationTable[] =
{
    // Mother,              Father,              Mutated Offspring
    // --- Route 101 / 102 / 103 examples ---
    { SPECIES_ZIGZAGOON,    SPECIES_POOCHYENA,   SPECIES_ZIGZAGOON_GALAR },
    { SPECIES_POOCHYENA,    SPECIES_ZIGZAGOON,   SPECIES_NICKIT },
    { SPECIES_LOTAD,        SPECIES_WINGULL,      SPECIES_DUCKLETT },
    { SPECIES_WINGULL,      SPECIES_LOTAD,        SPECIES_PSYDUCK },
    { SPECIES_SEEDOT,       SPECIES_POOCHYENA,   SPECIES_ZORUA },
    { SPECIES_SURSKIT,      SPECIES_LOTAD,        SPECIES_DEWPIDER },
    { SPECIES_WURMPLE,      SPECIES_SURSKIT,      SPECIES_WIMPOD },
};

static u16 TryApplyBreedingMutation(u16 species, struct DayCare *daycare, u8 *parentSlots)
{
    u32 i;
    u16 motherSpecies, fatherSpecies;
    u16 motherBaseSpecies, fatherBaseSpecies;

    // 1 in P_BREEDING_MUTATION_CHANCE chance to attempt a mutation
    if ((Random() % P_BREEDING_MUTATION_CHANCE) != 0)
        return species;

    // Get the base egg species of each parent (so evolved forms match too)
    motherSpecies = GetBoxMonData(&daycare->mons[parentSlots[0]].mon, MON_DATA_SPECIES);
    fatherSpecies = GetBoxMonData(&daycare->mons[parentSlots[1]].mon, MON_DATA_SPECIES);
    motherBaseSpecies = GetEggSpecies(motherSpecies);
    fatherBaseSpecies = GetEggSpecies(fatherSpecies);

    for (i = 0; i < ARRAY_COUNT(sBreedingMutationTable); i++)
    {
        if (sBreedingMutationTable[i].motherBaseSpecies == motherBaseSpecies
         && sBreedingMutationTable[i].fatherBaseSpecies == fatherBaseSpecies)
        {
            return sBreedingMutationTable[i].mutatedSpecies;
        }
    }

    // No match found in table, keep original species
    return species;
}
#endif // P_BREEDING_MUTATIONS

static void GiveMoveIfItem(struct Pokemon *mon, struct DayCare *daycare)
{
    u16 i, species = GetMonData(mon, MON_DATA_SPECIES);
    u32 motherItem = GetBoxMonData(&daycare->mons[0].mon, MON_DATA_HELD_ITEM);
    u32 fatherItem = GetBoxMonData(&daycare->mons[1].mon, MON_DATA_HELD_ITEM);

    for (i = 0; i < ARRAY_COUNT(sBreedingSpecialMoveItemTable); i++)
    {
        if (sBreedingSpecialMoveItemTable[i].offspring == species
            && (motherItem == sBreedingSpecialMoveItemTable[i].item ||
                fatherItem == sBreedingSpecialMoveItemTable[i].item))
        {
            if (GiveMoveToMon(mon, sBreedingSpecialMoveItemTable[i].move) == MON_HAS_MAX_MOVES)
                DeleteFirstMoveAndGiveMoveToMon(mon, sBreedingSpecialMoveItemTable[i].move);
        }
    }
}

STATIC_ASSERT(P_SCATTERBUG_LINE_FORM_BREED == SPECIES_SCATTERBUG_ICY_SNOW || (P_SCATTERBUG_LINE_FORM_BREED >= SPECIES_SCATTERBUG_POLAR && P_SCATTERBUG_LINE_FORM_BREED <= SPECIES_SCATTERBUG_POKEBALL), ScatterbugLineFormBreedMustBeAValidScatterbugForm);

static u16 DetermineEggSpeciesAndParentSlots(struct DayCare *daycare, u8 *parentSlots)
{
    u32 i;
    u32 species[DAYCARE_MON_COUNT];
    u32 eggSpecies, parentSpecies;
    bool32 hasMotherEverstone, hasFatherEverstone, motherIsForeign, fatherIsForeign;
    bool32 motherEggSpecies, fatherEggSpecies;
    u32 currentRegion = GetCurrentRegion();

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        species[i] = GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SPECIES);
        if (species[i] == SPECIES_DITTO)
        {
            parentSlots[0] = i ^ 1;
            parentSlots[1] = i;
        }
        else if (GetBoxMonGender(&daycare->mons[i].mon) == MON_FEMALE)
        {
            parentSlots[0] = i;
            parentSlots[1] = i ^ 1;
        }
    }

    motherEggSpecies = GetEggSpecies(species[parentSlots[0]]);
    fatherEggSpecies = GetEggSpecies(species[parentSlots[1]]);
    hasMotherEverstone = GetItemHoldEffect(GetBoxMonData(&daycare->mons[parentSlots[0]].mon, MON_DATA_HELD_ITEM)) == HOLD_EFFECT_PREVENT_EVOLVE;
    hasFatherEverstone = GetItemHoldEffect(GetBoxMonData(&daycare->mons[parentSlots[1]].mon, MON_DATA_HELD_ITEM)) == HOLD_EFFECT_PREVENT_EVOLVE;
    motherIsForeign = IsSpeciesForeignRegionalForm(motherEggSpecies, currentRegion);
    fatherIsForeign = IsSpeciesForeignRegionalForm(fatherEggSpecies, currentRegion);

    if (hasMotherEverstone)
        parentSpecies = motherEggSpecies;
    else if (fatherIsForeign && hasFatherEverstone)
        parentSpecies = fatherEggSpecies;
    else if (motherIsForeign)
        parentSpecies = GetRegionalFormByRegion(motherEggSpecies, currentRegion);
    else
        parentSpecies = motherEggSpecies;

    eggSpecies = GetEggSpecies(parentSpecies);

    if (eggSpecies == SPECIES_NIDORAN_F && daycare->offspringPersonality & EGG_GENDER_MALE)
        eggSpecies = SPECIES_NIDORAN_M;
    else if (eggSpecies == SPECIES_ILLUMISE && daycare->offspringPersonality & EGG_GENDER_MALE)
        eggSpecies = SPECIES_VOLBEAT;
    else if (P_NIDORAN_M_DITTO_BREED >= GEN_5 && eggSpecies == SPECIES_NIDORAN_M && !(daycare->offspringPersonality & EGG_GENDER_MALE))
        eggSpecies = SPECIES_NIDORAN_F;
    else if (P_NIDORAN_M_DITTO_BREED >= GEN_5 && eggSpecies == SPECIES_VOLBEAT && !(daycare->offspringPersonality & EGG_GENDER_MALE))
        eggSpecies = SPECIES_ILLUMISE;
    else if (eggSpecies == SPECIES_MANAPHY)
        eggSpecies = SPECIES_PHIONE;
    else if (GET_BASE_SPECIES_ID(eggSpecies) == SPECIES_ROTOM)
        eggSpecies = SPECIES_ROTOM;
    else if (GET_BASE_SPECIES_ID(eggSpecies) == SPECIES_SCATTERBUG)
        eggSpecies = P_SCATTERBUG_LINE_FORM_BREED;
    else if (GET_BASE_SPECIES_ID(eggSpecies) == SPECIES_FURFROU)
        eggSpecies = SPECIES_FURFROU;
    else if (eggSpecies == SPECIES_SINISTEA_ANTIQUE)
        eggSpecies = SPECIES_SINISTEA_PHONY;
    else if (eggSpecies == SPECIES_POLTCHAGEIST_ARTISAN)
        eggSpecies = SPECIES_POLTCHAGEIST_COUNTERFEIT;
    // To avoid single-stage Totem Pokémon to breed more of themselves.
    else if (eggSpecies == SPECIES_MIMIKYU_TOTEM_DISGUISED)
        eggSpecies = SPECIES_MIMIKYU_DISGUISED;
    else if (eggSpecies == SPECIES_TOGEDEMARU_TOTEM)
        eggSpecies = SPECIES_TOGEDEMARU;

    // Make Ditto the "mother" slot if the other daycare mon is male.
    if (species[parentSlots[1]] == SPECIES_DITTO && GetBoxMonGender(&daycare->mons[parentSlots[0]].mon) != MON_FEMALE)
    {
        u8 ditto = parentSlots[1];
        parentSlots[1] = parentSlots[0];
        parentSlots[0] = ditto;
    }

    return eggSpecies;
}

static void _GiveEggFromDaycare(struct DayCare *daycare)
{
    struct Pokemon egg;
    u16 species;
    u8 parentSlots[DAYCARE_MON_COUNT] = {0};
    bool8 isEgg;

    if (GetDaycareCompatibilityScore(daycare) == PARENTS_INCOMPATIBLE)
        return;

    species = DetermineEggSpeciesAndParentSlots(daycare, parentSlots);
#if P_BREEDING_MUTATIONS == TRUE
    species = TryApplyBreedingMutation(species, daycare, parentSlots);
#endif
    if (P_INCENSE_BREEDING < GEN_9)
        AlterEggSpeciesWithIncenseItem(&species, daycare);
    SetInitialEggData(&egg, species, daycare);
    InheritIVs(&egg, daycare);
    InheritPokeball(&egg, &daycare->mons[parentSlots[1]].mon, &daycare->mons[parentSlots[0]].mon);
    BuildEggMoveset(&egg, &daycare->mons[parentSlots[1]].mon, &daycare->mons[parentSlots[0]].mon);
    if (P_ABILITY_INHERITANCE >= GEN_6)
        InheritAbility(&egg, &daycare->mons[parentSlots[1]].mon, &daycare->mons[parentSlots[0]].mon);

    GiveMoveIfItem(&egg, daycare);

    isEgg = TRUE;
    SetMonData(&egg, MON_DATA_IS_EGG, &isEgg);
    gPlayerParty[PARTY_SIZE - 1] = egg;
    CompactPartySlots();
    CalculatePlayerPartyCount();
    RemoveEggFromDayCare(daycare);
}

void CreateEgg(struct Pokemon *mon, u16 species, bool8 setHotSpringsLocation)
{
    u8 metLevel;
    enum PokeBall ball;
    u8 language;
    metloc_u8_t metLocation;
    u8 isEgg;

    CreateMon(mon, species, EGG_HATCH_LEVEL, USE_RANDOM_IVS, FALSE, 0, OT_ID_PLAYER_ID, 0);
    metLevel = 0;
    ball = BALL_POKE;
    language = LANGUAGE_JAPANESE;
    SetMonData(mon, MON_DATA_POKEBALL, &ball);
    SetMonData(mon, MON_DATA_NICKNAME, sJapaneseEggNickname);
    SetMonData(mon, MON_DATA_FRIENDSHIP, &gSpeciesInfo[species].eggCycles);
    SetMonData(mon, MON_DATA_MET_LEVEL, &metLevel);
    SetMonData(mon, MON_DATA_LANGUAGE, &language);
    if (setHotSpringsLocation)
    {
        metLocation = METLOC_SPECIAL_EGG;
        SetMonData(mon, MON_DATA_MET_LOCATION, &metLocation);
    }

    isEgg = TRUE;
    SetMonData(mon, MON_DATA_IS_EGG, &isEgg);
}

static void SetInitialEggData(struct Pokemon *mon, u16 species, struct DayCare *daycare)
{
    u32 personality;
    enum PokeBall ball;
    u8 metLevel;
    u8 language;

    personality = daycare->offspringPersonality;
    CreateMon(mon, species, EGG_HATCH_LEVEL, USE_RANDOM_IVS, TRUE, personality, OT_ID_PLAYER_ID, 0);
    metLevel = 0;
    ball = BALL_POKE;
    language = LANGUAGE_JAPANESE;
    SetMonData(mon, MON_DATA_POKEBALL, &ball);
    SetMonData(mon, MON_DATA_NICKNAME, sJapaneseEggNickname);
    SetMonData(mon, MON_DATA_FRIENDSHIP, &gSpeciesInfo[species].eggCycles);
    SetMonData(mon, MON_DATA_MET_LEVEL, &metLevel);
    SetMonData(mon, MON_DATA_LANGUAGE, &language);
}

void GiveEggFromDaycare(void)
{
    _GiveEggFromDaycare(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
}

static bool8 TryProduceOrHatchEgg(struct DayCare *daycare)
{
    u32 i, validEggs = 0;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        if (GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SANITY_HAS_SPECIES))
        {
            if (daycare->training)
                daycare->mons[i].steps++;
            validEggs++;
        }
    }

    // Check if an egg should be produced
    if (daycare->offspringPersonality == 0 && validEggs == DAYCARE_MON_COUNT && (daycare->mons[1].steps & 0xFF) == 0xFF)
    {
        u8 compatibility = ModifyBreedingScoreForOvalCharm(GetDaycareCompatibilityScore(daycare));
        if (compatibility > (Random() * 100u) / USHRT_MAX)
            TriggerPendingDaycareEgg();
    }

    // Try to hatch Egg
    daycare->stepCounter++;
    if (((P_EGG_CYCLE_LENGTH <= GEN_3 || P_EGG_CYCLE_LENGTH == GEN_7) && daycare->stepCounter >= 256)
     || (P_EGG_CYCLE_LENGTH == GEN_4 && daycare->stepCounter >= 255)
     || ((P_EGG_CYCLE_LENGTH == GEN_5 || P_EGG_CYCLE_LENGTH == GEN_6) && daycare->stepCounter >= 257)
     || (P_EGG_CYCLE_LENGTH >= GEN_8 && daycare->stepCounter >= 128))
    {
        u32 eggCycles;
        u8 toSub = GetEggCyclesToSubtract();

        daycare->stepCounter = 0;

        for (i = 0; i < gPlayerPartyCount; i++)
        {
            if (!GetMonData(&gPlayerParty[i], MON_DATA_IS_EGG))
                continue;
            if (GetMonData(&gPlayerParty[i], MON_DATA_SANITY_IS_BAD_EGG))
                continue;

            eggCycles = GetMonData(&gPlayerParty[i], MON_DATA_FRIENDSHIP);
            if (eggCycles != 0)
            {
                if (eggCycles >= toSub)
                    eggCycles -= toSub;
                else
                    eggCycles -= 1;

                SetMonData(&gPlayerParty[i], MON_DATA_FRIENDSHIP, &eggCycles);
            }
            else
            {
                gSpecialVar_0x8004 = i;
                return TRUE;
            }
        }
    }

    return FALSE;
}

bool8 ShouldEggHatch(void)
{
    // Iterate all ranch slots for step counting and egg production
    u8 savedSlot = gRanchActiveSlot;
    for (u8 s = 0; s < RANCH_SLOT_COUNT; s++)
    {
        gRanchActiveSlot = s;
        if (TryProduceOrHatchEgg(&gSaveBlock1Ptr->ranchSlots[s]))
        {
            gRanchActiveSlot = savedSlot;
            return TRUE;
        }
    }
    gRanchActiveSlot = savedSlot;
    return FALSE;
}

static bool8 IsEggPending(struct DayCare *daycare)
{
    return (daycare->offspringPersonality != 0) && FlagGet(FLAG_PENDING_RANCH_EGG_START + gRanchActiveSlot);
}

// gStringVar1 = first mon's nickname
// gStringVar2 = second mon's nickname
// gStringVar3 = first mon trainer's name
static void _GetDaycareMonNicknames(struct DayCare *daycare)
{
    u8 otName[max(12, PLAYER_NAME_LENGTH + 1)];
    if (GetBoxMonData(&daycare->mons[0].mon, MON_DATA_SPECIES) != 0)
    {
        GetBoxMonNickname(&daycare->mons[0].mon, gStringVar1);
        GetBoxMonData(&daycare->mons[0].mon, MON_DATA_OT_NAME, otName);
        StringCopy(gStringVar3, otName);
    }

    if (GetBoxMonData(&daycare->mons[1].mon, MON_DATA_SPECIES) != 0)
    {
        GetBoxMonNickname(&daycare->mons[1].mon, gStringVar2);
    }
}

u16 GetSelectedMonNicknameAndSpecies(void)
{
    GetBoxMonNickname(&gPlayerParty[GetCursorSelectionMonId()].box, gStringVar1);
    return GetBoxMonData(&gPlayerParty[GetCursorSelectionMonId()].box, MON_DATA_SPECIES);
}

void GetDaycareMonNicknames(void)
{
    _GetDaycareMonNicknames(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
}

u8 GetDaycareState(void)
{
    u8 numMons;
    if (IsEggPending(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]))
    {
        return DAYCARE_EGG_WAITING;
    }

    numMons = CountPokemonInDaycare(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
    if (numMons != 0)
    {
        return numMons + 1; // DAYCARE_ONE_MON or DAYCARE_TWO_MONS
    }

    return DAYCARE_NO_MONS;
}

static u8 UNUSED GetDaycarePokemonCount(void)
{
    u8 ret = CountPokemonInDaycare(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
    if (ret)
        return ret;

    return 0;
}

// Determine if the two given egg group lists contain any of the
// same egg groups.
static bool8 EggGroupsOverlap(u16 *eggGroups1, u16 *eggGroups2)
{
    s32 i, j;

    for (i = 0; i < EGG_GROUPS_PER_MON; i++)
    {
        for (j = 0; j < EGG_GROUPS_PER_MON; j++)
        {
            if (eggGroups1[i] == eggGroups2[j])
                return TRUE;
        }
    }

    return FALSE;
}

u8 GetDaycareCompatibilityScore(struct DayCare *daycare)
{
    u32 i;
    u16 eggGroups[DAYCARE_MON_COUNT][EGG_GROUPS_PER_MON];
    u16 species[DAYCARE_MON_COUNT];
    u32 trainerIds[DAYCARE_MON_COUNT];
    u32 genders[DAYCARE_MON_COUNT];

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        u32 personality;

        species[i] = GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SPECIES);
        trainerIds[i] = GetBoxMonData(&daycare->mons[i].mon, MON_DATA_OT_ID);
        personality = GetBoxMonData(&daycare->mons[i].mon, MON_DATA_PERSONALITY);
        genders[i] = GetGenderFromSpeciesAndPersonality(species[i], personality);
        eggGroups[i][0] = gSpeciesInfo[species[i]].eggGroups[0];
        eggGroups[i][1] = gSpeciesInfo[species[i]].eggGroups[1];
    }

    // check unbreedable egg group
    if (eggGroups[0][0] == EGG_GROUP_NO_EGGS_DISCOVERED || eggGroups[1][0] == EGG_GROUP_NO_EGGS_DISCOVERED)
        return PARENTS_INCOMPATIBLE;
    // two Ditto can't breed
    if (eggGroups[0][0] == EGG_GROUP_DITTO && eggGroups[1][0] == EGG_GROUP_DITTO)
        return PARENTS_INCOMPATIBLE;

    // one parent is Ditto
    if (eggGroups[0][0] == EGG_GROUP_DITTO || eggGroups[1][0] == EGG_GROUP_DITTO)
    {
        if (trainerIds[0] == trainerIds[1])
            return PARENTS_LOW_COMPATIBILITY;

        return PARENTS_MED_COMPATIBILITY;
    }
    // neither parent is Ditto
    else
    {
        if (genders[0] == genders[1])
            return PARENTS_INCOMPATIBLE;
        if (genders[0] == MON_GENDERLESS || genders[1] == MON_GENDERLESS)
            return PARENTS_INCOMPATIBLE;
        if (!EggGroupsOverlap(eggGroups[0], eggGroups[1]))
            return PARENTS_INCOMPATIBLE;

        if (species[0] == species[1])
        {
            if (trainerIds[0] == trainerIds[1])
                return PARENTS_MED_COMPATIBILITY; // same species, same trainer

            return PARENTS_MAX_COMPATIBILITY; // same species, different trainers
        }
        else
        {
            if (trainerIds[0] != trainerIds[1])
                return PARENTS_MED_COMPATIBILITY; // different species, different trainers

            return PARENTS_LOW_COMPATIBILITY; // different species, same trainer
        }
    }
}

static u8 GetDaycareCompatibilityScoreFromSave(void)
{
    // Changed to also store result for scripts
    gSpecialVar_Result = GetDaycareCompatibilityScore(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot]);
    return gSpecialVar_Result;
}

void SetDaycareCompatibilityString(void)
{
    u8 whichString;
    u8 relationshipScore;

    relationshipScore = GetDaycareCompatibilityScoreFromSave();
    whichString = 0;
    if (relationshipScore == PARENTS_INCOMPATIBLE)
        whichString = 3;
    if (relationshipScore == PARENTS_LOW_COMPATIBILITY)
        whichString = 2;
    if (relationshipScore == PARENTS_MED_COMPATIBILITY)
        whichString = 1;
    if (relationshipScore == PARENTS_MAX_COMPATIBILITY)
        whichString = 0;

    StringCopy(gStringVar4, sCompatibilityMessages[whichString]);
}

bool8 NameHasGenderSymbol(const u8 *name, u8 genderRatio)
{
    u8 i;
    u8 symbolsCount[GENDER_COUNT];
    symbolsCount[MALE] = symbolsCount[FEMALE] = 0;

    for (i = 0; name[i] != EOS; i++)
    {
        if (name[i] == CHAR_MALE)
            symbolsCount[MALE]++;
        if (name[i] == CHAR_FEMALE)
            symbolsCount[FEMALE]++;
    }

    if (genderRatio == MON_MALE   && symbolsCount[MALE] != 0 && symbolsCount[FEMALE] == 0)
        return TRUE;
    if (genderRatio == MON_FEMALE && symbolsCount[FEMALE] != 0 && symbolsCount[MALE] == 0)
        return TRUE;

    return FALSE;
}

static u8 *AppendGenderSymbol(u8 *name, u8 gender)
{
    if (gender == MON_MALE)
    {
        if (!NameHasGenderSymbol(name, MON_MALE))
            return StringAppend(name, gText_MaleSymbol4);
    }
    else if (gender == MON_FEMALE)
    {
        if (!NameHasGenderSymbol(name, MON_FEMALE))
            return StringAppend(name, gText_FemaleSymbol4);
    }

    return StringAppend(name, gText_GenderlessSymbol);
}

static u8 *AppendMonGenderSymbol(u8 *name, struct BoxPokemon *boxMon)
{
    return AppendGenderSymbol(name, GetBoxMonGender(boxMon));
}

static void UNUSED GetDaycareLevelMenuText(struct DayCare *daycare, u8 *dest)
{
    u8 monNames[DAYCARE_MON_COUNT][POKEMON_NAME_BUFFER_SIZE];
    u8 i;

    *dest = EOS;
    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        GetBoxMonNickname(&daycare->mons[i].mon, monNames[i]);
        AppendMonGenderSymbol(monNames[i], &daycare->mons[i].mon);
    }

    StringCopy(dest, monNames[0]);
    StringAppend(dest, gText_NewLine2);
    StringAppend(dest, monNames[1]);
    StringAppend(dest, gText_NewLine2);
    StringAppend(dest, gText_Exit4);
}

static void UNUSED GetDaycareLevelMenuLevelText(struct DayCare *daycare, u8 *dest)
{
    u8 i;
    u8 level;
    u8 text[20];

    *dest = EOS;
    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        StringAppend(dest, gText_Lv);
        level = GetLevelAfterDaycareSteps(&daycare->mons[i].mon, daycare->mons[i].steps);
        ConvertIntToDecimalStringN(text, level, STR_CONV_MODE_LEFT_ALIGN, 3);
        StringAppend(dest, text);
        StringAppend(dest, gText_NewLine2);
    }
}

static void DaycareAddTextPrinter(u8 windowId, const u8 *text, u32 x, u32 y)
{
    struct TextPrinterTemplate printer;

    printer.currentChar = text;
    printer.windowId = windowId;
    printer.fontId = FONT_NORMAL;
    printer.x = x;
    printer.y = y;
    printer.currentX = x;
    printer.currentY = y;
    printer.unk = 0;
    gTextFlags.useAlternateDownArrow = 0;
    printer.letterSpacing = 0;
    printer.lineSpacing = 1;
    printer.fgColor = 2;
    printer.bgColor = 1;
    printer.shadowColor = 3;

    AddTextPrinter(&printer, TEXT_SKIP_DRAW, NULL);
}

static void DaycarePrintMonNickname(struct DayCare *daycare, u8 windowId, u32 daycareSlotId, u32 y)
{
    u8 nickname[POKEMON_NAME_BUFFER_SIZE];
    GetBoxMonNickname(&daycare->mons[daycareSlotId].mon, nickname);
    AppendMonGenderSymbol(nickname, &daycare->mons[daycareSlotId].mon);
    DaycareAddTextPrinter(windowId, nickname, 8, y);
}

static void DaycarePrintMonLvl(struct DayCare *daycare, u8 windowId, u32 daycareSlotId, u32 y)
{
    u8 level;
    u32 x;
    u8 lvlText[12];
    u8 intText[8];

    StringCopy(lvlText, gText_Lv);
    level = GetLevelAfterDaycareSteps(&daycare->mons[daycareSlotId].mon, daycare->mons[daycareSlotId].steps);
    ConvertIntToDecimalStringN(intText, level, STR_CONV_MODE_LEFT_ALIGN, 3);
    StringAppend(lvlText, intText);
    x = GetStringRightAlignXOffset(FONT_NORMAL, lvlText, 112);
    DaycareAddTextPrinter(windowId, lvlText, x, y);
}

static void DaycarePrintMonInfo(u8 windowId, u32 daycareSlotId, u8 y)
{
    if (daycareSlotId < (unsigned) DAYCARE_MON_COUNT)
    {
        DaycarePrintMonNickname(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot], windowId, daycareSlotId, y);
        DaycarePrintMonLvl(&gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot], windowId, daycareSlotId, y);
    }
}

#define tMenuListTaskId     data[0]
#define tWindowId           data[1]

static void Task_HandleDaycareLevelMenuInput(u8 taskId)
{
    u32 input = ListMenu_ProcessInput(gTasks[taskId].tMenuListTaskId);

    if (JOY_NEW(A_BUTTON))
    {
        switch (input)
        {
        case 0:
        case 1:
            gSpecialVar_Result = input;
            break;
        case DAYCARE_LEVEL_MENU_EXIT:
            gSpecialVar_Result = DAYCARE_EXITED_LEVEL_MENU;
            break;
        }
        DestroyListMenuTask(gTasks[taskId].tMenuListTaskId, NULL, NULL);
        ClearStdWindowAndFrame(gTasks[taskId].tWindowId, TRUE);
        RemoveWindow(gTasks[taskId].tWindowId);
        DestroyTask(taskId);
        ScriptContext_Enable();
    }
    else if (JOY_NEW(B_BUTTON))
    {
        gSpecialVar_Result = DAYCARE_EXITED_LEVEL_MENU;
        DestroyListMenuTask(gTasks[taskId].tMenuListTaskId, NULL, NULL);
        ClearStdWindowAndFrame(gTasks[taskId].tWindowId, TRUE);
        RemoveWindow(gTasks[taskId].tWindowId);
        DestroyTask(taskId);
        ScriptContext_Enable();
    }
}

void ShowDaycareLevelMenu(void)
{
    struct ListMenuTemplate menuTemplate;
    u8 windowId;
    u8 listMenuTaskId;
    u8 daycareMenuTaskId;

    windowId = AddWindow(&sDaycareLevelMenuWindowTemplate);
    DrawStdWindowFrame(windowId, FALSE);

    menuTemplate = sDaycareListMenuLevelTemplate;
    menuTemplate.windowId = windowId;
    listMenuTaskId = ListMenuInit(&menuTemplate, 0, 0);

    CopyWindowToVram(windowId, COPYWIN_FULL);

    daycareMenuTaskId = CreateTask(Task_HandleDaycareLevelMenuInput, 3);
    gTasks[daycareMenuTaskId].tMenuListTaskId = listMenuTaskId;
    gTasks[daycareMenuTaskId].tWindowId = windowId;
}

#undef tMenuListTaskId
#undef tWindowId

void ChooseSendDaycareMon(void)
{
    ChooseMonForDaycare();
    gMain.savedCallback = CB2_ReturnToField;
}

static u8 ModifyBreedingScoreForOvalCharm(u8 score)
{
    if (CheckBagHasItem(ITEM_OVAL_CHARM, 1))
    {
        switch (score)
        {
        case 20:
            return 40;
        case 50:
            return 80;
        case 70:
            return 88;
        }
    }

    return score;
}

// =====================================================
// Ranch Breeding System — New Special Functions
// =====================================================

// Sets the active ranch slot from gSpecialVar_0x8004.
// Called from scripts before any pen-specific operation.
void RanchSetActiveSlot(void)
{
    u8 slot = gSpecialVar_0x8004;
    if (slot >= RANCH_SLOT_COUNT)
        slot = 0;
    gRanchActiveSlot = slot;
}

// Returns the state of the currently active pen (same semantics as GetDaycareState).
// Result goes into gSpecialVar_Result.
void RanchGetPenState(void)
{
    gSpecialVar_Result = GetDaycareState();
}

// Counts how many pens have a pending egg flag set.
// Result goes into gSpecialVar_Result.
void RanchCountPendingEggs(void)
{
    u8 count = 0;
    u8 i;
    for (i = 0; i < RANCH_SLOT_COUNT; i++)
    {
        if (FlagGet(FLAG_PENDING_RANCH_EGG_START + i))
            count++;
    }
    gSpecialVar_Result = count;
}

// Collects eggs from all pens that have a pending egg, adding them to the party.
// Stops if the party is full. Returns number of eggs collected in gSpecialVar_Result.
void RanchCollectAllEggs(void)
{
    u8 collected = 0;
    u8 savedSlot = gRanchActiveSlot;
    u8 i;

    for (i = 0; i < RANCH_SLOT_COUNT; i++)
    {
        if (FlagGet(FLAG_PENDING_RANCH_EGG_START + i) && CalculatePlayerPartyCount() < PARTY_SIZE)
        {
            gRanchActiveSlot = i;
            _GiveEggFromDaycare(&gSaveBlock1Ptr->ranchSlots[i]);
            FlagClear(FLAG_PENDING_RANCH_EGG_START + i);
            collected++;
        }
    }

    gRanchActiveSlot = savedSlot;
    gSpecialVar_Result = collected;
}

// Builds the pen-selection multichoice menu with species/gender info.
// Each entry is formatted as "Pen N (Species♂, Species♀)".
// Pushes 9 items onto the dynamic multichoice stack (8 pens + Back).
// IMPORTANT: MultichoiceDynamic system calls Free() on each item.name,
// so each name must be Alloc'd.
#define PEN_STR_LEN 60

static u8 *AppendGenderChar(u8 *dst, u8 gender)
{
    if (gender == MON_MALE)
        *dst++ = CHAR_MALE;
    else if (gender == MON_FEMALE)
        *dst++ = CHAR_FEMALE;
    return dst;
}

void RanchBuildPenMenu(void)
{
    u8 i;
    u8 scratch[PEN_STR_LEN];
    u16 pensUnlocked = VarGet(VAR_RANCH_PENS_UNLOCKED);
    if (pensUnlocked == 0) pensUnlocked = 1; // default: 1 pen
    if (pensUnlocked > RANCH_SLOT_COUNT) pensUnlocked = RANCH_SLOT_COUNT;

    for (i = 0; i < pensUnlocked; i++)
    {
        struct DayCare *pen = &gSaveBlock1Ptr->ranchSlots[i];
        u8 *p = scratch;
        u16 species0 = GetBoxMonData(&pen->mons[0].mon, MON_DATA_SPECIES);
        u16 species1 = GetBoxMonData(&pen->mons[1].mon, MON_DATA_SPECIES);
        struct ListMenuItem item;
        u8 *allocBuf;

        // "Pen N"
        *p++ = CHAR_P;
        *p++ = CHAR_e;
        *p++ = CHAR_n;
        *p++ = CHAR_SPACE;
        *p++ = CHAR_1 + i;
        *p = EOS;

        if (species0 != SPECIES_NONE || species1 != SPECIES_NONE)
        {
            *p++ = CHAR_SPACE;
            *p++ = CHAR_LEFT_PAREN;
            *p = EOS;

            if (species0 != SPECIES_NONE)
            {
                p = StringAppend(p, GetSpeciesName(species0));
                u8 gender0 = GetBoxMonGender(&pen->mons[0].mon);
                p = AppendGenderChar(p, gender0);
                *p = EOS;
            }

            if (species0 != SPECIES_NONE && species1 != SPECIES_NONE)
            {
                *p++ = CHAR_COMMA;
                *p++ = CHAR_SPACE;
                *p = EOS;
            }

            if (species1 != SPECIES_NONE)
            {
                p = StringAppend(p, GetSpeciesName(species1));
                u8 gender1 = GetBoxMonGender(&pen->mons[1].mon);
                p = AppendGenderChar(p, gender1);
                *p = EOS;
            }

            *p++ = CHAR_RIGHT_PAREN;
            *p = EOS;
        }

        // Append "!" if an egg is ready in this pen
        if (FlagGet(FLAG_PENDING_RANCH_EGG_START + i))
        {
            *p++ = CHAR_SPACE;
            *p++ = CHAR_EXCL_MARK;
            *p = EOS;
        }

        // Alloc and copy — the multichoice system will Free() this
        allocBuf = Alloc(PEN_STR_LEN);
        StringCopy(allocBuf, scratch);
        item.name = allocBuf;
        item.id = i;
        MultichoiceDynamic_PushElement(item);
    }

    // "Back" as the last option
    {
        struct ListMenuItem backItem;
        u8 *allocBuf;
        u8 *p = scratch;
        *p++ = CHAR_B;
        *p++ = CHAR_a;
        *p++ = CHAR_c;
        *p++ = CHAR_k;
        *p = EOS;
        allocBuf = Alloc(PEN_STR_LEN);
        StringCopy(allocBuf, scratch);
        backItem.name = allocBuf;
        backItem.id = 8;
        MultichoiceDynamic_PushElement(backItem);
    }
}

// Sets up overworld Pokemon sprites for RanchEntrance map.
// For each ranch slot (8 pens × 2 mons = 16 total):
//   - If mon present: sets VAR_OBJ_GFX_ID_N, clears FLAG_TEMP_(N+1) to show.
//   - If mon absent: sets FLAG_TEMP_(N+1) to hide the object event.
void RanchSetupOverworldMons(void)
{
    u32 i, j;

    // First, hide all 16 object events
    for (i = 0; i < RANCH_SLOT_COUNT * 2; i++)
        FlagSet(FLAG_TEMP_F + i);

    // Then show the ones that have a mon
    for (i = 0; i < RANCH_SLOT_COUNT; i++)
    {
        for (j = 0; j < DAYCARE_MON_COUNT; j++)
        {
            u32 idx = i * 2 + j;
            u16 species = GetBoxMonData(&gSaveBlock1Ptr->ranchSlots[i].mons[j].mon, MON_DATA_SPECIES);

            if (species != SPECIES_NONE)
            {
                u32 gfx = species;
                bool32 isShiny = IsMonShiny((struct Pokemon *)&gSaveBlock1Ptr->ranchSlots[i].mons[j].mon);
                u8 gender = GetBoxMonGender(&gSaveBlock1Ptr->ranchSlots[i].mons[j].mon);

                gfx += OBJ_EVENT_MON;
                if (isShiny)
                    gfx += OBJ_EVENT_MON_SHINY;
                if (gender == MON_FEMALE)
                    gfx += OBJ_EVENT_MON_FEMALE;

                VarSet(VAR_OBJ_GFX_ID_0 + idx, (u16)gfx);
                VarSet(VAR_TEMP_0 + idx, 0);
                FlagClear(FLAG_TEMP_F + idx);
            }
        }
    }
}

// Returns the training flag for the active pen into VAR_RESULT.
// 0 = NO (mons don't gain XP), 1 = YES (mons gain XP).
void RanchGetTrainingState(void)
{
    gSpecialVar_Result = gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].training;
}

// Toggles the training flag for the active pen.
void RanchToggleTraining(void)
{
    gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].training ^= 1;
}

// Returns 1 if the active pen has a trainer hired, 0 otherwise.
// Pen index (0-based) must be < VAR_RANCH_TRAINERS_HIRED.
void RanchHasTrainer(void)
{
    u16 trainersHired = VarGet(VAR_RANCH_TRAINERS_HIRED);
    gSpecialVar_Result = (gRanchActiveSlot < trainersHired) ? 1 : 0;
}
