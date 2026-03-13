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
#include "fake_rtc.h"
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
static void ShowEggNotification(u8 penSlot);

// RAM buffers used to assist with BuildEggMoveset()
EWRAM_DATA static u16 sHatchedEggLevelUpMoves[EGG_LVL_UP_MOVES_ARRAY_COUNT] = {0};
EWRAM_DATA static u16 sHatchedEggFatherMoves[MAX_MON_MOVES] = {0};
EWRAM_DATA static u16 sHatchedEggFinalMoves[MAX_MON_MOVES] = {0};
EWRAM_DATA static u16 sHatchedEggEggMoves[EGG_MOVES_ARRAY_COUNT] = {0};
EWRAM_DATA static u16 sHatchedEggMotherMoves[MAX_MON_MOVES] = {0};

// Egg notification popup
static EWRAM_INIT u8 sEggNotifWindowId = WINDOW_NONE;
static const u8 sText_EggPen[] = _("EGG: PEN ");

#define EGG_NOTIF_DURATION 120 // frames (~2 seconds at 60fps)
#define tTimer data[0]
#define tWindowId data[1]

static void Task_EggNotificationPopup(u8 taskId)
{
    struct Task *task = &gTasks[taskId];

    switch (task->data[15]) // state
    {
    case 0:
        {
            // Create a small window at top-right: 10 tiles wide, 2 tiles tall
            // Frame border adds 1 tile on each side, so leave room:
            // tilemapLeft 19 + width 10 + 1 border = 30 (screen width)
            struct WindowTemplate template = {
                .bg = 0,
                .tilemapLeft = 19,
                .tilemapTop = 1,    // leave 1 tile for top frame border
                .width = 10,
                .height = 2,
                .paletteNum = DLG_WINDOW_PALETTE_NUM,
                .baseBlock = 0x16C,
            };

            u8 windowId = AddWindow(&template);
            task->tWindowId = windowId;
            sEggNotifWindowId = windowId;

            // Fill window background and draw border
            FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
            LoadMessageBoxAndBorderGfx();
            DrawStdWindowFrame(windowId, TRUE);

            // Build the text: "EGG: PEN x"
            u8 text[16];
            u8 *ptr = StringCopy(text, sText_EggPen);
            ConvertIntToDecimalStringN(ptr, task->data[2] + 1, STR_CONV_MODE_LEFT_ALIGN, 1);

            // Print text centered vertically
            u8 colors[3] = {TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_LIGHT_GRAY};
            AddTextPrinterParameterized3(windowId, FONT_SMALL, 2, 2, colors, TEXT_SKIP_DRAW, text);

            PutWindowTilemap(windowId);
            CopyWindowToVram(windowId, COPYWIN_FULL);

            task->tTimer = EGG_NOTIF_DURATION;
            task->data[15] = 1;
        }
        break;
    case 1:
        if (--task->tTimer <= 0)
        {
            // Clean up window AND its frame border
            u8 windowId = task->tWindowId;
            ClearStdWindowAndFrameToTransparent(windowId, TRUE);
            RemoveWindow(windowId);
            sEggNotifWindowId = WINDOW_NONE;
            DestroyTask(taskId);
        }
        break;
    }
}

static void ShowEggNotification(u8 penSlot)
{
    // If a previous notification is still showing, destroy it first
    u8 existingTask = FindTaskIdByFunc(Task_EggNotificationPopup);
    if (existingTask != TASK_NONE)
    {
        if (sEggNotifWindowId != WINDOW_NONE)
        {
            ClearStdWindowAndFrameToTransparent(sEggNotifWindowId, TRUE);
            RemoveWindow(sEggNotifWindowId);
            sEggNotifWindowId = WINDOW_NONE;
        }
        DestroyTask(existingTask);
    }

    u8 taskId = CreateTask(Task_EggNotificationPopup, 90);
    gTasks[taskId].data[2] = penSlot; // pen index to display
    gTasks[taskId].data[15] = 0;      // initial state
}

#undef tTimer
#undef tWindowId
#undef EGG_NOTIF_DURATION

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

static u32 GetFakeRtcTotalMinutes(void)
{
    struct SiiRtcInfo *rtc = FakeRtc_GetCurrentTime();
    if (rtc == NULL)
        return 0;
    // Convert fakeRTC to a flat minute count (ignoring year/month for simplicity;
    // day is sufficient for relative deltas within reasonable play sessions)
    return ((u32)rtc->day * 24 * 60) + ((u32)rtc->hour * 60) + (u32)rtc->minute;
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
    daycare->minuteAccumulator = 0;
    daycare->lastEggCheckMinute = 0;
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
    ShowEggNotification(gRanchActiveSlot);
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

#if P_BREEDING_STAT_INHERITANCE
static void ApplyBreedingStatInheritance(struct Pokemon *egg, struct DayCare *daycare)
{
    static const u8 sStatFields[] = {
        MON_DATA_MAX_HP, MON_DATA_ATK, MON_DATA_DEF,
        MON_DATA_SPEED, MON_DATA_SPATK, MON_DATA_SPDEF,
    };
    static const u8 sIvFields[] = {
        MON_DATA_HP_IV, MON_DATA_ATK_IV, MON_DATA_DEF_IV,
        MON_DATA_SPEED_IV, MON_DATA_SPATK_IV, MON_DATA_SPDEF_IV,
    };
    u32 i, j;
    struct Pokemon parent;

    for (j = 0; j < DAYCARE_MON_COUNT; j++)
    {
        BoxMonToMon(&daycare->mons[j].mon, &parent);
        CalculateMonStats(&parent);

        for (i = 0; i < NUM_STATS; i++)
        {
            u32 parentStat = GetMonData(&parent, sStatFields[i]);
            u32 contribution = parentStat * P_BREEDING_STAT_INHERITANCE_PCT / 100;
            if (contribution < 1)
                contribution = 1;

            u32 curIV = GetMonData(egg, sIvFields[i]);
            curIV = min(curIV + contribution, MAX_PER_STAT_IVS);
            SetMonData(egg, sIvFields[i], &curIV);
        }
    }
    CalculateMonStats(egg);
}
#endif // P_BREEDING_STAT_INHERITANCE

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
    daycare->minuteAccumulator = 0;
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
static const struct BreedingMutationEntry sBreedingMutationTable[] =
{
    // Mother,              Father,              Mutated Offspring
    // --- #1 TREECKO (Monster/Dragon) as Mother ---
    { SPECIES_TREECKO         , SPECIES_MUDKIP          , SPECIES_TREECKO          }, // Monster
    { SPECIES_TREECKO         , SPECIES_WHISMUR         , SPECIES_TREECKO          }, // Monster
    { SPECIES_TREECKO         , SPECIES_MAGIKARP        , SPECIES_TREECKO          }, // Dragon
    { SPECIES_TREECKO         , SPECIES_ARON            , SPECIES_TREECKO          }, // Monster
    { SPECIES_TREECKO         , SPECIES_TRAPINCH        , SPECIES_TREECKO          }, // Dragon
    { SPECIES_TREECKO         , SPECIES_SWABLU          , SPECIES_TREECKO          }, // Dragon
    { SPECIES_TREECKO         , SPECIES_SEVIPER         , SPECIES_TREECKO          }, // Dragon
    { SPECIES_TREECKO         , SPECIES_FEEBAS          , SPECIES_TREECKO          }, // Dragon
    { SPECIES_TREECKO         , SPECIES_TROPIUS         , SPECIES_CHIKORITA          }, // Monster
    { SPECIES_TREECKO         , SPECIES_RHYHORN         , SPECIES_TREECKO          }, // Monster
    { SPECIES_TREECKO         , SPECIES_HORSEA          , SPECIES_SOBBLE          }, // Dragon
    { SPECIES_TREECKO         , SPECIES_BAGON           , SPECIES_TREECKO          }, // Dragon

    // --- #4 TORCHIC (Field) as Mother ---
    { SPECIES_TORCHIC         , SPECIES_POOCHYENA       , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_ZIGZAGOON       , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SEEDOT          , SPECIES_ROWLET          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SLAKOTH         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_WHISMUR         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SKITTY          , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_MAWILE          , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_ELECTRIKE       , SPECIES_WATTREL          }, // Field
    { SPECIES_TORCHIC         , SPECIES_WAILMER         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_NUMEL           , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_TORKOAL         , SPECIES_FLETCHLING          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SPOINK          , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SANDSHREW       , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SPINDA          , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_ZANGOOSE        , SPECIES_HAWLUCHA          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SEVIPER         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_KECLEON         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_ABSOL           , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_VULPIX          , SPECIES_GROWLITHE          }, // Field
    { SPECIES_TORCHIC         , SPECIES_PIKACHU         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_PSYDUCK         , SPECIES_FLAMIGO          }, // Field
    { SPECIES_TORCHIC         , SPECIES_GIRAFARIG       , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_PHANPY          , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_RHYHORN         , SPECIES_TORCHIC          }, // Field
    { SPECIES_TORCHIC         , SPECIES_SPHEAL          , SPECIES_PIPLUP          }, // Field

    // --- #7 MUDKIP (Monster/Water1) as Mother ---
    { SPECIES_MUDKIP          , SPECIES_TREECKO         , SPECIES_MUDKIP           }, // Monster
    { SPECIES_MUDKIP          , SPECIES_LOTAD           , SPECIES_WOOPER           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_WINGULL         , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_SURSKIT         , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_WHISMUR         , SPECIES_CROAGUNK           }, // Monster
    { SPECIES_MUDKIP          , SPECIES_MARILL          , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_ARON            , SPECIES_MUDKIP           }, // Monster
    { SPECIES_MUDKIP          , SPECIES_CORPHISH        , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_FEEBAS          , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_TROPIUS         , SPECIES_MUDKIP           }, // Monster
    { SPECIES_MUDKIP          , SPECIES_PSYDUCK         , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_RHYHORN         , SPECIES_MUDKIP           }, // Monster
    { SPECIES_MUDKIP          , SPECIES_SPHEAL          , SPECIES_TYMPOLE           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_CLAMPERL        , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_RELICANTH       , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_CORSOLA         , SPECIES_MUDKIP           }, // Water1
    { SPECIES_MUDKIP          , SPECIES_HORSEA          , SPECIES_MUDKIP           }, // Water1

    // --- #10 POOCHYENA (Field) as Mother ---
    { SPECIES_POOCHYENA       , SPECIES_TORCHIC         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_ZIGZAGOON       , SPECIES_LILLIPUP        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SEEDOT          , SPECIES_SKIDDO        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SLAKOTH         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_WHISMUR         , SPECIES_GREAVARD        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SKITTY          , SPECIES_FURFROU        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_MAWILE          , SPECIES_FIDOUGH        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_ELECTRIKE       , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_WAILMER         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_NUMEL           , SPECIES_HOUNDOUR        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_TORKOAL         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SPOINK          , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SANDSHREW       , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SPINDA          , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_ZANGOOSE        , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SEVIPER         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_KECLEON         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_ABSOL           , SPECIES_ZORUA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_VULPIX          , SPECIES_GROWLITHE        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_PIKACHU         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_PSYDUCK         , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_GIRAFARIG       , SPECIES_POOCHYENA        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_PHANPY          , SPECIES_MASCHIFF        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_RHYHORN         , SPECIES_ROCKRUFF        }, // Field
    { SPECIES_POOCHYENA       , SPECIES_SPHEAL          , SPECIES_POOCHYENA        }, // Field

    // --- #12 ZIGZAGOON (Field) as Mother ---
    { SPECIES_ZIGZAGOON       , SPECIES_TORCHIC         , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_POOCHYENA       , SPECIES_ZIGZAGOON_GALAR        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SEEDOT          , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SLAKOTH         , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_WHISMUR         , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SKITTY          , SPECIES_SENTRET        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_MAWILE          , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_ELECTRIKE       , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_WAILMER         , SPECIES_BIDOOF        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_NUMEL           , SPECIES_SKWOVET        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_TORKOAL         , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SPOINK          , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SANDSHREW       , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SPINDA          , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_ZANGOOSE        , SPECIES_PATRAT        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SEVIPER         , SPECIES_STUNKY        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_KECLEON         , SPECIES_SHROODLE        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_ABSOL           , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_VULPIX          , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_PIKACHU         , SPECIES_RATTATA        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_PSYDUCK         , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_GIRAFARIG       , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_PHANPY          , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_RHYHORN         , SPECIES_ZIGZAGOON        }, // Field
    { SPECIES_ZIGZAGOON       , SPECIES_SPHEAL          , SPECIES_BUIZEL        }, // Field

    // --- #15 WURMPLE (Bug) as Mother ---
    { SPECIES_WURMPLE         , SPECIES_SURSKIT         , SPECIES_WIMPOD          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_NINCADA         , SPECIES_WEEDLE          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_VOLBEAT         , SPECIES_SEWADDLE          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_ILLUMISE        , SPECIES_SEWADDLE          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_TRAPINCH        , SPECIES_CATERPIE          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_ANORITH         , SPECIES_SCATTERBUG          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_PINSIR          , SPECIES_GRUBBIN          }, // Bug
    { SPECIES_WURMPLE         , SPECIES_HERACROSS       , SPECIES_WURMPLE          }, // Bug

    // --- #20 LOTAD (Water1/Grass) as Mother ---
    { SPECIES_LOTAD           , SPECIES_MUDKIP          , SPECIES_FROAKIE            }, // Water1
    { SPECIES_LOTAD           , SPECIES_SEEDOT          , SPECIES_LOTAD            }, // Grass
    { SPECIES_LOTAD           , SPECIES_WINGULL         , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_SURSKIT         , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_SHROOMISH       , SPECIES_LOTAD            }, // Grass
    { SPECIES_LOTAD           , SPECIES_MARILL          , SPECIES_TADBULB            }, // Water1
    { SPECIES_LOTAD           , SPECIES_ODDISH          , SPECIES_LOTAD            }, // Grass
    { SPECIES_LOTAD           , SPECIES_ROSELIA         , SPECIES_LOTAD            }, // Grass
    { SPECIES_LOTAD           , SPECIES_CACNEA          , SPECIES_PINCURCHIN            }, // Grass
    { SPECIES_LOTAD           , SPECIES_CORPHISH        , SPECIES_PARAS            }, // Water1
    { SPECIES_LOTAD           , SPECIES_FEEBAS          , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_TROPIUS         , SPECIES_LOTAD            }, // Grass
    { SPECIES_LOTAD           , SPECIES_PSYDUCK         , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_SPHEAL          , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_CLAMPERL        , SPECIES_PYUKUMUKU            }, // Water1
    { SPECIES_LOTAD           , SPECIES_RELICANTH       , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_CORSOLA         , SPECIES_LOTAD            }, // Water1
    { SPECIES_LOTAD           , SPECIES_HORSEA          , SPECIES_LOTAD            }, // Water1

    // --- #23 SEEDOT (Field/Grass) as Mother ---
    { SPECIES_SEEDOT          , SPECIES_TORCHIC         , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_POOCHYENA       , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_ZIGZAGOON       , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_LOTAD           , SPECIES_BURMY           }, // Grass
    { SPECIES_SEEDOT          , SPECIES_SHROOMISH       , SPECIES_GOSSIFLEUR           }, // Grass
    { SPECIES_SEEDOT          , SPECIES_SLAKOTH         , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_WHISMUR         , SPECIES_SMOLIV           }, // Field
    { SPECIES_SEEDOT          , SPECIES_SKITTY          , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_MAWILE          , SPECIES_COMFEY           }, // Field
    { SPECIES_SEEDOT          , SPECIES_ELECTRIKE       , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_ODDISH          , SPECIES_BELLSPROUT           }, // Grass
    { SPECIES_SEEDOT          , SPECIES_ROSELIA         , SPECIES_SUNKERN           }, // Grass
    { SPECIES_SEEDOT          , SPECIES_WAILMER         , SPECIES_PUMPKABOO           }, // Field
    { SPECIES_SEEDOT          , SPECIES_NUMEL           , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_TORKOAL         , SPECIES_TURTWIG           }, // Field
    { SPECIES_SEEDOT          , SPECIES_SPOINK          , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_SANDSHREW       , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_SPINDA          , SPECIES_CHERUBI           }, // Field
    { SPECIES_SEEDOT          , SPECIES_CACNEA          , SPECIES_TANGELA           }, // Grass
    { SPECIES_SEEDOT          , SPECIES_ZANGOOSE        , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_SEVIPER         , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_KECLEON         , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_TROPIUS         , SPECIES_PINECO           }, // Grass
    { SPECIES_SEEDOT          , SPECIES_ABSOL           , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_VULPIX          , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_PIKACHU         , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_PSYDUCK         , SPECIES_EXEGGCUTE           }, // Field
    { SPECIES_SEEDOT          , SPECIES_GIRAFARIG       , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_PHANPY          , SPECIES_SEEDOT           }, // Field
    { SPECIES_SEEDOT          , SPECIES_RHYHORN         , SPECIES_FERROSEED           }, // Field
    { SPECIES_SEEDOT          , SPECIES_SPHEAL          , SPECIES_SEEDOT           }, // Field

    // --- #26 TAILLOW (Flying) as Mother ---
    { SPECIES_TAILLOW         , SPECIES_WINGULL         , SPECIES_STARLY          }, // Flying
    { SPECIES_TAILLOW         , SPECIES_ZUBAT           , SPECIES_TAILLOW          }, // Flying
    { SPECIES_TAILLOW         , SPECIES_DODUO           , SPECIES_PIDGEY          }, // Flying
    { SPECIES_TAILLOW         , SPECIES_SKARMORY        , SPECIES_TAILLOW          }, // Flying
    { SPECIES_TAILLOW         , SPECIES_SWABLU          , SPECIES_RUFFLET          }, // Flying
    { SPECIES_TAILLOW         , SPECIES_NATU            , SPECIES_CHATOT          }, // Flying

    // --- #28 WINGULL (Water1/Flying) as Mother ---
    { SPECIES_WINGULL         , SPECIES_MUDKIP          , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_LOTAD           , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_TAILLOW         , SPECIES_STARLY          }, // Flying
    { SPECIES_WINGULL         , SPECIES_SURSKIT         , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_MARILL          , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_ZUBAT           , SPECIES_SQUAWKABILLY          }, // Flying
    { SPECIES_WINGULL         , SPECIES_DODUO           , SPECIES_BOMBIRDIER          }, // Flying
    { SPECIES_WINGULL         , SPECIES_SKARMORY        , SPECIES_VULLABY          }, // Flying
    { SPECIES_WINGULL         , SPECIES_SWABLU          , SPECIES_WINGULL          }, // Flying
    { SPECIES_WINGULL         , SPECIES_CORPHISH        , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_FEEBAS          , SPECIES_STUNFISK          }, // Water1
    { SPECIES_WINGULL         , SPECIES_PSYDUCK         , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_NATU            , SPECIES_WINGULL          }, // Flying
    { SPECIES_WINGULL         , SPECIES_SPHEAL          , SPECIES_EISCUE          }, // Water1
    { SPECIES_WINGULL         , SPECIES_CLAMPERL        , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_RELICANTH       , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_CORSOLA         , SPECIES_WINGULL          }, // Water1
    { SPECIES_WINGULL         , SPECIES_HORSEA          , SPECIES_WINGULL          }, // Water1

    // --- #30 RALTS (HumanLike/Amorphous) as Mother ---
    { SPECIES_RALTS           , SPECIES_ABRA            , SPECIES_ESPURR            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_MAKUHITA        , SPECIES_RALTS            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_SABLEYE         , SPECIES_GOTHITA            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_MACHOP          , SPECIES_RALTS            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_MEDITITE        , SPECIES_MIENFOO            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_VOLBEAT         , SPECIES_RALTS            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_ILLUMISE        , SPECIES_RALTS            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_GULPIN          , SPECIES_RALTS            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_SLUGMA          , SPECIES_CHARCADET            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_GRIMER          , SPECIES_RALTS            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_KOFFING         , SPECIES_RALTS            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_SPINDA          , SPECIES_RALTS            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_CACNEA          , SPECIES_RALTS            }, // HumanLike
    { SPECIES_RALTS           , SPECIES_CASTFORM        , SPECIES_SMEARGLE            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_SHUPPET         , SPECIES_RALTS            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_DUSKULL         , SPECIES_RALTS            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_CHIMECHO        , SPECIES_RALTS            }, // Amorphous
    { SPECIES_RALTS           , SPECIES_WOBBUFFET       , SPECIES_RALTS            }, // Amorphous

    // --- #33 SURSKIT (Water1/Bug) as Mother ---
    { SPECIES_SURSKIT         , SPECIES_MUDKIP          , SPECIES_RELLOR          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_WURMPLE         , SPECIES_LARVESTA          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_LOTAD           , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_WINGULL         , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_NINCADA         , SPECIES_DEWPIDER          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_MARILL          , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_VOLBEAT         , SPECIES_JOLTIK          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_ILLUMISE        , SPECIES_JOLTIK          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_TRAPINCH        , SPECIES_SURSKIT          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_CORPHISH        , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_ANORITH         , SPECIES_SURSKIT          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_FEEBAS          , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_PSYDUCK         , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_PINSIR          , SPECIES_SPINARAK          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_HERACROSS       , SPECIES_TAROUNTULA          }, // Bug
    { SPECIES_SURSKIT         , SPECIES_SPHEAL          , SPECIES_SNOM          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_CLAMPERL        , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_RELICANTH       , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_CORSOLA         , SPECIES_SURSKIT          }, // Water1
    { SPECIES_SURSKIT         , SPECIES_HORSEA          , SPECIES_SURSKIT          }, // Water1

    // --- #35 SHROOMISH (Fairy/Grass) as Mother ---
    { SPECIES_SHROOMISH       , SPECIES_LOTAD           , SPECIES_SHROOMISH        }, // Grass
    { SPECIES_SHROOMISH       , SPECIES_SEEDOT          , SPECIES_SHROOMISH        }, // Grass
    { SPECIES_SHROOMISH       , SPECIES_MARILL          , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_SKITTY          , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_MAWILE          , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_PLUSLE          , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_MINUN           , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_ODDISH          , SPECIES_FOONGUS        }, // Grass
    { SPECIES_SHROOMISH       , SPECIES_ROSELIA         , SPECIES_SHROOMISH        }, // Fairy/Grass
    { SPECIES_SHROOMISH       , SPECIES_CACNEA          , SPECIES_SHROOMISH        }, // Grass
    { SPECIES_SHROOMISH       , SPECIES_JIGGLYPUFF      , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_CASTFORM        , SPECIES_MORELULL        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_TROPIUS         , SPECIES_SHROOMISH        }, // Grass
    { SPECIES_SHROOMISH       , SPECIES_PIKACHU         , SPECIES_SHROOMISH        }, // Fairy
    { SPECIES_SHROOMISH       , SPECIES_SNORUNT         , SPECIES_SHROOMISH        }, // Fairy

    // --- #37 SLAKOTH (Field) as Mother ---
    { SPECIES_SLAKOTH         , SPECIES_TORCHIC         , SPECIES_CHIMCHAR          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_POOCHYENA       , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_ZIGZAGOON       , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SEEDOT          , SPECIES_PANSAGE          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_WHISMUR         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SKITTY          , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_MAWILE          , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_ELECTRIKE       , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_WAILMER         , SPECIES_PANPOUR          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_NUMEL           , SPECIES_PANSEAR          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_TORKOAL         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SPOINK          , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SANDSHREW       , SPECIES_SNEASEL          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SPINDA          , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_ZANGOOSE        , SPECIES_MANKEY          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SEVIPER         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_KECLEON         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_ABSOL           , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_VULPIX          , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_PIKACHU         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_PSYDUCK         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_GIRAFARIG       , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_PHANPY          , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_RHYHORN         , SPECIES_SLAKOTH          }, // Field
    { SPECIES_SLAKOTH         , SPECIES_SPHEAL          , SPECIES_SLAKOTH          }, // Field

    // --- #40 ABRA (HumanLike) as Mother ---
    { SPECIES_ABRA            , SPECIES_RALTS           , SPECIES_ESPURR             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_MAKUHITA        , SPECIES_ABRA             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_SABLEYE         , SPECIES_ABRA             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_MACHOP          , SPECIES_ABRA             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_MEDITITE        , SPECIES_RIOLU             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_VOLBEAT         , SPECIES_ABRA             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_ILLUMISE        , SPECIES_ABRA             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_SPINDA          , SPECIES_PASSIMIAN             }, // HumanLike
    { SPECIES_ABRA            , SPECIES_CACNEA          , SPECIES_ABRA             }, // HumanLike

    // --- #43 NINCADA (Bug) as Mother ---
    { SPECIES_NINCADA         , SPECIES_WURMPLE         , SPECIES_KARRABLAST          }, // Bug
    { SPECIES_NINCADA         , SPECIES_SURSKIT         , SPECIES_NINCADA          }, // Bug
    { SPECIES_NINCADA         , SPECIES_VOLBEAT         , SPECIES_VENONAT          }, // Bug
    { SPECIES_NINCADA         , SPECIES_ILLUMISE        , SPECIES_VENONAT          }, // Bug
    { SPECIES_NINCADA         , SPECIES_TRAPINCH        , SPECIES_NINCADA          }, // Bug
    { SPECIES_NINCADA         , SPECIES_ANORITH         , SPECIES_NYMBLE          }, // Bug
    { SPECIES_NINCADA         , SPECIES_PINSIR          , SPECIES_COMBEE          }, // Bug
    { SPECIES_NINCADA         , SPECIES_HERACROSS       , SPECIES_SKORUPI          }, // Bug

    // --- #46 WHISMUR (Monster/Field) as Mother ---
    { SPECIES_WHISMUR         , SPECIES_TREECKO         , SPECIES_WHISMUR          }, // Monster
    { SPECIES_WHISMUR         , SPECIES_TORCHIC         , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_MUDKIP          , SPECIES_WHISMUR          }, // Monster
    { SPECIES_WHISMUR         , SPECIES_POOCHYENA       , SPECIES_SNUBBULL          }, // Field
    { SPECIES_WHISMUR         , SPECIES_ZIGZAGOON       , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SEEDOT          , SPECIES_GROOKEY          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SLAKOTH         , SPECIES_DUNSPARCE          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SKITTY          , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_MAWILE          , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_ARON            , SPECIES_WHISMUR          }, // Monster
    { SPECIES_WHISMUR         , SPECIES_ELECTRIKE       , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_WAILMER         , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_NUMEL           , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_TORKOAL         , SPECIES_LARVITAR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SPOINK          , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SANDSHREW       , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SPINDA          , SPECIES_AUDINO          }, // Field
    { SPECIES_WHISMUR         , SPECIES_ZANGOOSE        , SPECIES_LICKITUNG          }, // Field
    { SPECIES_WHISMUR         , SPECIES_SEVIPER         , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_KECLEON         , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_TROPIUS         , SPECIES_WHISMUR          }, // Monster
    { SPECIES_WHISMUR         , SPECIES_ABSOL           , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_VULPIX          , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_PIKACHU         , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_PSYDUCK         , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_GIRAFARIG       , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_PHANPY          , SPECIES_WHISMUR          }, // Field
    { SPECIES_WHISMUR         , SPECIES_RHYHORN         , SPECIES_WHISMUR          }, // Monster/Field
    { SPECIES_WHISMUR         , SPECIES_SPHEAL          , SPECIES_WHISMUR          }, // Field

    // --- #48 MAKUHITA (HumanLike) as Mother ---
    { SPECIES_MAKUHITA        , SPECIES_RALTS           , SPECIES_MAKUHITA         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_ABRA            , SPECIES_MAKUHITA         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_SABLEYE         , SPECIES_MAKUHITA         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_MACHOP          , SPECIES_THROH         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_MEDITITE        , SPECIES_SAWK         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_VOLBEAT         , SPECIES_MAKUHITA         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_ILLUMISE        , SPECIES_MAKUHITA         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_SPINDA          , SPECIES_AIPOM         }, // HumanLike
    { SPECIES_MAKUHITA        , SPECIES_CACNEA          , SPECIES_MAKUHITA         }, // HumanLike

    // --- #50 GOLDEEN (Water2) as Mother ---
    { SPECIES_GOLDEEN         , SPECIES_MAGIKARP        , SPECIES_GOLDEEN          }, // Water2
    { SPECIES_GOLDEEN         , SPECIES_CARVANHA        , SPECIES_BASCULIN          }, // Water2
    { SPECIES_GOLDEEN         , SPECIES_WAILMER         , SPECIES_GOLDEEN          }, // Water2
    { SPECIES_GOLDEEN         , SPECIES_BARBOACH        , SPECIES_TATSUGIRI          }, // Water2
    { SPECIES_GOLDEEN         , SPECIES_RELICANTH       , SPECIES_GOLDEEN          }, // Water2
    { SPECIES_GOLDEEN         , SPECIES_CHINCHOU        , SPECIES_GOLDEEN          }, // Water2
    { SPECIES_GOLDEEN         , SPECIES_LUVDISC         , SPECIES_GOLDEEN          }, // Water2

    // --- #52 MAGIKARP (Water2/Dragon) as Mother ---
    { SPECIES_MAGIKARP        , SPECIES_TREECKO         , SPECIES_MAGIKARP         }, // Dragon
    { SPECIES_MAGIKARP        , SPECIES_GOLDEEN         , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_CARVANHA        , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_WAILMER         , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_TRAPINCH        , SPECIES_MAGIKARP         }, // Dragon
    { SPECIES_MAGIKARP        , SPECIES_SWABLU          , SPECIES_MAGIKARP         }, // Dragon
    { SPECIES_MAGIKARP        , SPECIES_SEVIPER         , SPECIES_MAGIKARP         }, // Dragon
    { SPECIES_MAGIKARP        , SPECIES_BARBOACH        , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_FEEBAS          , SPECIES_WISHIWASHI         }, // Dragon
    { SPECIES_MAGIKARP        , SPECIES_RELICANTH       , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_CHINCHOU        , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_LUVDISC         , SPECIES_MAGIKARP         }, // Water2
    { SPECIES_MAGIKARP        , SPECIES_HORSEA          , SPECIES_MAGIKARP         }, // Dragon
    { SPECIES_MAGIKARP        , SPECIES_BAGON           , SPECIES_MAGIKARP         }, // Dragon

    // --- #55 MARILL (Water1/Fairy) as Mother ---
    { SPECIES_MARILL          , SPECIES_MUDKIP          , SPECIES_POLIWAG           }, // Water1
    { SPECIES_MARILL          , SPECIES_LOTAD           , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_WINGULL         , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_SURSKIT         , SPECIES_INKAY           }, // Water1
    { SPECIES_MARILL          , SPECIES_SHROOMISH       , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_SKITTY          , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_MAWILE          , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_PLUSLE          , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_MINUN           , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_ROSELIA         , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_CORPHISH        , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_JIGGLYPUFF      , SPECIES_CHANSEY           }, // Fairy
    { SPECIES_MARILL          , SPECIES_FEEBAS          , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_CASTFORM        , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_PIKACHU         , SPECIES_TOGEDEMARU           }, // Fairy
    { SPECIES_MARILL          , SPECIES_PSYDUCK         , SPECIES_DUCKLETT           }, // Water1
    { SPECIES_MARILL          , SPECIES_SNORUNT         , SPECIES_MARILL           }, // Fairy
    { SPECIES_MARILL          , SPECIES_SPHEAL          , SPECIES_OSHAWOTT           }, // Water1
    { SPECIES_MARILL          , SPECIES_CLAMPERL        , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_RELICANTH       , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_CORSOLA         , SPECIES_MARILL           }, // Water1
    { SPECIES_MARILL          , SPECIES_HORSEA          , SPECIES_MARILL           }, // Water1

    // --- #57 GEODUDE (Mineral) as Mother ---
    { SPECIES_GEODUDE         , SPECIES_NOSEPASS        , SPECIES_ROGGENROLA          }, // Mineral
    { SPECIES_GEODUDE         , SPECIES_SNORUNT         , SPECIES_GEODUDE          }, // Mineral

    // --- #60 NOSEPASS (Mineral) as Mother ---
    { SPECIES_NOSEPASS        , SPECIES_GEODUDE         , SPECIES_ROGGENROLA         }, // Mineral
    { SPECIES_NOSEPASS        , SPECIES_SNORUNT         , SPECIES_NOSEPASS         }, // Mineral

    // --- #62 SKITTY (Field/Fairy) as Mother ---
    { SPECIES_SKITTY          , SPECIES_TORCHIC         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_POOCHYENA       , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_ZIGZAGOON       , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_SEEDOT          , SPECIES_SPRIGATITO           }, // Field
    { SPECIES_SKITTY          , SPECIES_SHROOMISH       , SPECIES_SKITTY           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_SLAKOTH         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_WHISMUR         , SPECIES_BUNEARY           }, // Field
    { SPECIES_SKITTY          , SPECIES_MARILL          , SPECIES_SKITTY           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_MAWILE          , SPECIES_SKITTY           }, // Field/Fairy
    { SPECIES_SKITTY          , SPECIES_ELECTRIKE       , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_PLUSLE          , SPECIES_SKITTY           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_MINUN           , SPECIES_SKITTY           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_ROSELIA         , SPECIES_SKITTY           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_WAILMER         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_NUMEL           , SPECIES_LITLEO           }, // Field
    { SPECIES_SKITTY          , SPECIES_TORKOAL         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_SPOINK          , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_SANDSHREW       , SPECIES_BUNNELBY           }, // Field
    { SPECIES_SKITTY          , SPECIES_SPINDA          , SPECIES_MEOWTH           }, // Field
    { SPECIES_SKITTY          , SPECIES_ZANGOOSE        , SPECIES_LITTEN           }, // Field
    { SPECIES_SKITTY          , SPECIES_SEVIPER         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_JIGGLYPUFF      , SPECIES_GLAMEOW           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_CASTFORM        , SPECIES_EEVEE           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_KECLEON         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_ABSOL           , SPECIES_PURRLOIN           }, // Field
    { SPECIES_SKITTY          , SPECIES_VULPIX          , SPECIES_SCORBUNNY           }, // Field
    { SPECIES_SKITTY          , SPECIES_PIKACHU         , SPECIES_SKITTY           }, // Field/Fairy
    { SPECIES_SKITTY          , SPECIES_PSYDUCK         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_GIRAFARIG       , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_PHANPY          , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_RHYHORN         , SPECIES_SKITTY           }, // Field
    { SPECIES_SKITTY          , SPECIES_SNORUNT         , SPECIES_SKITTY           }, // Fairy
    { SPECIES_SKITTY          , SPECIES_SPHEAL          , SPECIES_SKITTY           }, // Field

    // --- #64 ZUBAT (Flying) as Mother ---
    { SPECIES_ZUBAT           , SPECIES_TAILLOW         , SPECIES_ZUBAT            }, // Flying
    { SPECIES_ZUBAT           , SPECIES_WINGULL         , SPECIES_ZUBAT            }, // Flying
    { SPECIES_ZUBAT           , SPECIES_DODUO           , SPECIES_ZUBAT            }, // Flying
    { SPECIES_ZUBAT           , SPECIES_SKARMORY        , SPECIES_ZUBAT            }, // Flying
    { SPECIES_ZUBAT           , SPECIES_SWABLU          , SPECIES_NOIBAT            }, // Flying
    { SPECIES_ZUBAT           , SPECIES_NATU            , SPECIES_ZUBAT            }, // Flying

    // --- #67 TENTACOOL (Water3) as Mother ---
    { SPECIES_TENTACOOL       , SPECIES_CORPHISH        , SPECIES_CLOBBOPUS        }, // Water3
    { SPECIES_TENTACOOL       , SPECIES_LILEEP          , SPECIES_TOEDSCOOL        }, // Water3
    { SPECIES_TENTACOOL       , SPECIES_ANORITH         , SPECIES_TENTACOOL        }, // Water3
    { SPECIES_TENTACOOL       , SPECIES_CORSOLA         , SPECIES_MAREANIE        }, // Water3

    // --- #69 SABLEYE (HumanLike) as Mother ---
    { SPECIES_SABLEYE         , SPECIES_RALTS           , SPECIES_IMPIDIMP          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_ABRA            , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_MAKUHITA        , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_MACHOP          , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_MEDITITE        , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_VOLBEAT         , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_ILLUMISE        , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_SPINDA          , SPECIES_SABLEYE          }, // HumanLike
    { SPECIES_SABLEYE         , SPECIES_CACNEA          , SPECIES_SABLEYE          }, // HumanLike

    // --- #70 MAWILE (Field/Fairy) as Mother ---
    { SPECIES_MAWILE          , SPECIES_TORCHIC         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_POOCHYENA       , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_ZIGZAGOON       , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SEEDOT          , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SHROOMISH       , SPECIES_MAWILE           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_SLAKOTH         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_WHISMUR         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_MARILL          , SPECIES_MAWILE           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_SKITTY          , SPECIES_MAWILE           }, // Field/Fairy
    { SPECIES_MAWILE          , SPECIES_ELECTRIKE       , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_PLUSLE          , SPECIES_MAWILE           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_MINUN           , SPECIES_MAWILE           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_ROSELIA         , SPECIES_SPRITZEE           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_WAILMER         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_NUMEL           , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_TORKOAL         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SPOINK          , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SANDSHREW       , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SPINDA          , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_ZANGOOSE        , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SEVIPER         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_JIGGLYPUFF      , SPECIES_TINKATINK           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_CASTFORM        , SPECIES_HONEDGE           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_KECLEON         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_ABSOL           , SPECIES_PAWNIARD           }, // Field
    { SPECIES_MAWILE          , SPECIES_VULPIX          , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_PIKACHU         , SPECIES_MAWILE           }, // Field/Fairy
    { SPECIES_MAWILE          , SPECIES_PSYDUCK         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_GIRAFARIG       , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_PHANPY          , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_RHYHORN         , SPECIES_MAWILE           }, // Field
    { SPECIES_MAWILE          , SPECIES_SNORUNT         , SPECIES_KLEFKI           }, // Fairy
    { SPECIES_MAWILE          , SPECIES_SPHEAL          , SPECIES_MAWILE           }, // Field

    // --- #71 ARON (Monster) as Mother ---
    { SPECIES_ARON            , SPECIES_TREECKO         , SPECIES_ARON             }, // Monster
    { SPECIES_ARON            , SPECIES_MUDKIP          , SPECIES_ARON             }, // Monster
    { SPECIES_ARON            , SPECIES_WHISMUR         , SPECIES_ARON             }, // Monster
    { SPECIES_ARON            , SPECIES_TROPIUS         , SPECIES_ARON             }, // Monster
    { SPECIES_ARON            , SPECIES_RHYHORN         , SPECIES_SHIELDON             }, // Monster

    // --- #74 MACHOP (HumanLike) as Mother ---
    { SPECIES_MACHOP          , SPECIES_RALTS           , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_ABRA            , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_MAKUHITA        , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_SABLEYE         , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_MEDITITE        , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_VOLBEAT         , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_ILLUMISE        , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_SPINDA          , SPECIES_MACHOP           }, // HumanLike
    { SPECIES_MACHOP          , SPECIES_CACNEA          , SPECIES_MACHOP           }, // HumanLike

    // --- #77 MEDITITE (HumanLike) as Mother ---
    { SPECIES_MEDITITE        , SPECIES_RALTS           , SPECIES_MEDITITE         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_ABRA            , SPECIES_MEDITITE         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_MAKUHITA        , SPECIES_TIMBURR         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_SABLEYE         , SPECIES_SCRAGGY         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_MACHOP          , SPECIES_TYROGUE         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_VOLBEAT         , SPECIES_MEDITITE         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_ILLUMISE        , SPECIES_MEDITITE         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_SPINDA          , SPECIES_MEDITITE         }, // HumanLike
    { SPECIES_MEDITITE        , SPECIES_CACNEA          , SPECIES_MEDITITE         }, // HumanLike

    // --- #79 ELECTRIKE (Field) as Mother ---
    { SPECIES_ELECTRIKE       , SPECIES_TORCHIC         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_POOCHYENA       , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_ZIGZAGOON       , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SEEDOT          , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SLAKOTH         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_WHISMUR         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SKITTY          , SPECIES_YAMPER        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_MAWILE          , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_WAILMER         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_NUMEL           , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_TORKOAL         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SPOINK          , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SANDSHREW       , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SPINDA          , SPECIES_MAREEP        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_ZANGOOSE        , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SEVIPER         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_KECLEON         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_ABSOL           , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_VULPIX          , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_PIKACHU         , SPECIES_SHINX        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_PSYDUCK         , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_GIRAFARIG       , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_PHANPY          , SPECIES_ELECTRIKE        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_RHYHORN         , SPECIES_CYCLIZAR        }, // Field
    { SPECIES_ELECTRIKE       , SPECIES_SPHEAL          , SPECIES_ELECTRIKE        }, // Field

    // --- #81 PLUSLE (Fairy) as Mother ---
    { SPECIES_PLUSLE          , SPECIES_SHROOMISH       , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_MARILL          , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_SKITTY          , SPECIES_TANDEMAUS           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_MAWILE          , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_MINUN           , SPECIES_PACHIRISU           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_ROSELIA         , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_JIGGLYPUFF      , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_CASTFORM        , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_PIKACHU         , SPECIES_PLUSLE           }, // Fairy
    { SPECIES_PLUSLE          , SPECIES_SNORUNT         , SPECIES_PLUSLE           }, // Fairy

    // --- #82 MINUN (Fairy) as Mother ---
    { SPECIES_MINUN           , SPECIES_SHROOMISH       , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_MARILL          , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_SKITTY          , SPECIES_TANDEMAUS            }, // Fairy
    { SPECIES_MINUN           , SPECIES_MAWILE          , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_PLUSLE          , SPECIES_PACHIRISU            }, // Fairy
    { SPECIES_MINUN           , SPECIES_ROSELIA         , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_JIGGLYPUFF      , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_CASTFORM        , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_PIKACHU         , SPECIES_MINUN            }, // Fairy
    { SPECIES_MINUN           , SPECIES_SNORUNT         , SPECIES_MINUN            }, // Fairy

    // --- #87 VOLBEAT (Bug/HumanLike) as Mother ---
    { SPECIES_VOLBEAT         , SPECIES_WURMPLE         , SPECIES_BLIPBUG          }, // Bug
    { SPECIES_VOLBEAT         , SPECIES_RALTS           , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_SURSKIT         , SPECIES_VOLBEAT          }, // Bug
    { SPECIES_VOLBEAT         , SPECIES_ABRA            , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_NINCADA         , SPECIES_KRICKETOT          }, // Bug
    { SPECIES_VOLBEAT         , SPECIES_MAKUHITA        , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_SABLEYE         , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_MACHOP          , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_MEDITITE        , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_ILLUMISE        , SPECIES_VOLBEAT          }, // Bug/HumanLike
    { SPECIES_VOLBEAT         , SPECIES_SPINDA          , SPECIES_CUTIEFLY          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_TRAPINCH        , SPECIES_VOLBEAT          }, // Bug
    { SPECIES_VOLBEAT         , SPECIES_CACNEA          , SPECIES_VOLBEAT          }, // HumanLike
    { SPECIES_VOLBEAT         , SPECIES_ANORITH         , SPECIES_VOLBEAT          }, // Bug
    { SPECIES_VOLBEAT         , SPECIES_PINSIR          , SPECIES_VOLBEAT          }, // Bug
    { SPECIES_VOLBEAT         , SPECIES_HERACROSS       , SPECIES_VOLBEAT          }, // Bug

    // --- #88 ILLUMISE (Bug/HumanLike) as Mother ---
    { SPECIES_ILLUMISE        , SPECIES_WURMPLE         , SPECIES_BLIPBUG         }, // Bug
    { SPECIES_ILLUMISE        , SPECIES_RALTS           , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_SURSKIT         , SPECIES_LEDYBA         }, // Bug
    { SPECIES_ILLUMISE        , SPECIES_ABRA            , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_NINCADA         , SPECIES_KRICKETOT         }, // Bug
    { SPECIES_ILLUMISE        , SPECIES_MAKUHITA        , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_SABLEYE         , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_MACHOP          , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_MEDITITE        , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_VOLBEAT         , SPECIES_ILLUMISE         }, // Bug/HumanLike
    { SPECIES_ILLUMISE        , SPECIES_SPINDA          , SPECIES_CUTIEFLY         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_TRAPINCH        , SPECIES_ILLUMISE         }, // Bug
    { SPECIES_ILLUMISE        , SPECIES_CACNEA          , SPECIES_ILLUMISE         }, // HumanLike
    { SPECIES_ILLUMISE        , SPECIES_ANORITH         , SPECIES_ILLUMISE         }, // Bug
    { SPECIES_ILLUMISE        , SPECIES_PINSIR          , SPECIES_ILLUMISE         }, // Bug
    { SPECIES_ILLUMISE        , SPECIES_HERACROSS       , SPECIES_ILLUMISE         }, // Bug

    // --- #89 ODDISH (Grass) as Mother ---
    { SPECIES_ODDISH          , SPECIES_LOTAD           , SPECIES_ODDISH           }, // Grass
    { SPECIES_ODDISH          , SPECIES_SEEDOT          , SPECIES_ODDISH           }, // Grass
    { SPECIES_ODDISH          , SPECIES_SHROOMISH       , SPECIES_FOONGUS           }, // Grass
    { SPECIES_ODDISH          , SPECIES_ROSELIA         , SPECIES_BRAMBLIN           }, // Grass
    { SPECIES_ODDISH          , SPECIES_CACNEA          , SPECIES_ODDISH           }, // Grass
    { SPECIES_ODDISH          , SPECIES_TROPIUS         , SPECIES_ODDISH           }, // Grass

    // --- #92 DODUO (Flying) as Mother ---
    { SPECIES_DODUO           , SPECIES_TAILLOW         , SPECIES_PIDGEY            }, // Flying
    { SPECIES_DODUO           , SPECIES_WINGULL         , SPECIES_DODUO            }, // Flying
    { SPECIES_DODUO           , SPECIES_ZUBAT           , SPECIES_MURKROW            }, // Flying
    { SPECIES_DODUO           , SPECIES_SKARMORY        , SPECIES_SPEAROW            }, // Flying
    { SPECIES_DODUO           , SPECIES_SWABLU          , SPECIES_DODUO            }, // Flying
    { SPECIES_DODUO           , SPECIES_NATU            , SPECIES_FARFETCHD            }, // Flying

    // --- #94 ROSELIA (Fairy/Grass) as Mother ---
    { SPECIES_ROSELIA         , SPECIES_LOTAD           , SPECIES_ROSELIA          }, // Grass
    { SPECIES_ROSELIA         , SPECIES_SEEDOT          , SPECIES_BULBASAUR          }, // Grass
    { SPECIES_ROSELIA         , SPECIES_SHROOMISH       , SPECIES_ROSELIA          }, // Fairy/Grass
    { SPECIES_ROSELIA         , SPECIES_MARILL          , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_SKITTY          , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_MAWILE          , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_PLUSLE          , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_MINUN           , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_ODDISH          , SPECIES_PETILIL          }, // Grass
    { SPECIES_ROSELIA         , SPECIES_CACNEA          , SPECIES_MARACTUS          }, // Grass
    { SPECIES_ROSELIA         , SPECIES_JIGGLYPUFF      , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_CASTFORM        , SPECIES_FLABEBE          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_TROPIUS         , SPECIES_APPLIN          }, // Grass
    { SPECIES_ROSELIA         , SPECIES_PIKACHU         , SPECIES_ROSELIA          }, // Fairy
    { SPECIES_ROSELIA         , SPECIES_SNORUNT         , SPECIES_ROSELIA          }, // Fairy

    // --- #96 GULPIN (Amorphous) as Mother ---
    { SPECIES_GULPIN          , SPECIES_RALTS           , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_SLUGMA          , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_GRIMER          , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_KOFFING         , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_CASTFORM        , SPECIES_SWIRLIX           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_SHUPPET         , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_DUSKULL         , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_CHIMECHO        , SPECIES_GULPIN           }, // Amorphous
    { SPECIES_GULPIN          , SPECIES_WOBBUFFET       , SPECIES_GULPIN           }, // Amorphous

    // --- #98 CARVANHA (Water2) as Mother ---
    { SPECIES_CARVANHA        , SPECIES_GOLDEEN         , SPECIES_BASCULIN         }, // Water2
    { SPECIES_CARVANHA        , SPECIES_MAGIKARP        , SPECIES_CARVANHA         }, // Water2
    { SPECIES_CARVANHA        , SPECIES_WAILMER         , SPECIES_CARVANHA         }, // Water2
    { SPECIES_CARVANHA        , SPECIES_BARBOACH        , SPECIES_REMORAID         }, // Water2
    { SPECIES_CARVANHA        , SPECIES_RELICANTH       , SPECIES_CARVANHA         }, // Water2
    { SPECIES_CARVANHA        , SPECIES_CHINCHOU        , SPECIES_CARVANHA         }, // Water2
    { SPECIES_CARVANHA        , SPECIES_LUVDISC         , SPECIES_VELUZA         }, // Water2

    // --- #100 WAILMER (Field/Water2) as Mother ---
    { SPECIES_WAILMER         , SPECIES_TORCHIC         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_POOCHYENA       , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_ZIGZAGOON       , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_SEEDOT          , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_SLAKOTH         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_WHISMUR         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_GOLDEEN         , SPECIES_WAILMER          }, // Water2
    { SPECIES_WAILMER         , SPECIES_MAGIKARP        , SPECIES_WAILMER          }, // Water2
    { SPECIES_WAILMER         , SPECIES_SKITTY          , SPECIES_MILTANK          }, // Field
    { SPECIES_WAILMER         , SPECIES_MAWILE          , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_ELECTRIKE       , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_CARVANHA        , SPECIES_WAILMER          }, // Water2
    { SPECIES_WAILMER         , SPECIES_NUMEL           , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_TORKOAL         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_SPOINK          , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_SANDSHREW       , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_SPINDA          , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_ZANGOOSE        , SPECIES_SNORLAX          }, // Field
    { SPECIES_WAILMER         , SPECIES_SEVIPER         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_BARBOACH        , SPECIES_WAILMER          }, // Water2
    { SPECIES_WAILMER         , SPECIES_KECLEON         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_ABSOL           , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_VULPIX          , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_PIKACHU         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_PSYDUCK         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_GIRAFARIG       , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_PHANPY          , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_RHYHORN         , SPECIES_WAILMER          }, // Field
    { SPECIES_WAILMER         , SPECIES_SPHEAL          , SPECIES_DONDOZO          }, // Field
    { SPECIES_WAILMER         , SPECIES_RELICANTH       , SPECIES_WAILMER          }, // Water2
    { SPECIES_WAILMER         , SPECIES_CHINCHOU        , SPECIES_WAILMER          }, // Water2
    { SPECIES_WAILMER         , SPECIES_LUVDISC         , SPECIES_WAILMER          }, // Water2

    // --- #102 NUMEL (Field) as Mother ---
    { SPECIES_NUMEL           , SPECIES_TORCHIC         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_POOCHYENA       , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_ZIGZAGOON       , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SEEDOT          , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SLAKOTH         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_WHISMUR         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SKITTY          , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_MAWILE          , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_ELECTRIKE       , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_WAILMER         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_TORKOAL         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SPOINK          , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SANDSHREW       , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SPINDA          , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_ZANGOOSE        , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_SEVIPER         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_KECLEON         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_ABSOL           , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_VULPIX          , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_PIKACHU         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_PSYDUCK         , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_GIRAFARIG       , SPECIES_NUMEL            }, // Field
    { SPECIES_NUMEL           , SPECIES_PHANPY          , SPECIES_HEATMOR            }, // Field
    { SPECIES_NUMEL           , SPECIES_RHYHORN         , SPECIES_CRANIDOS            }, // Field
    { SPECIES_NUMEL           , SPECIES_SPHEAL          , SPECIES_NUMEL            }, // Field

    // --- #104 SLUGMA (Amorphous) as Mother ---
    { SPECIES_SLUGMA          , SPECIES_RALTS           , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_GULPIN          , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_GRIMER          , SPECIES_SHELLOS           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_KOFFING         , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_CASTFORM        , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_SHUPPET         , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_DUSKULL         , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_CHIMECHO        , SPECIES_SLUGMA           }, // Amorphous
    { SPECIES_SLUGMA          , SPECIES_WOBBUFFET       , SPECIES_SLUGMA           }, // Amorphous

    // --- #106 TORKOAL (Field) as Mother ---
    { SPECIES_TORKOAL         , SPECIES_TORCHIC         , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_POOCHYENA       , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_ZIGZAGOON       , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SEEDOT          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SLAKOTH         , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_WHISMUR         , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SKITTY          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_MAWILE          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_ELECTRIKE       , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_WAILMER         , SPECIES_LAPRAS          }, // Field
    { SPECIES_TORKOAL         , SPECIES_NUMEL           , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SPOINK          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SANDSHREW       , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SPINDA          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_ZANGOOSE        , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SEVIPER         , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_KECLEON         , SPECIES_CHEWTLE          }, // Field
    { SPECIES_TORKOAL         , SPECIES_ABSOL           , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_VULPIX          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_PIKACHU         , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_PSYDUCK         , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_GIRAFARIG       , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_PHANPY          , SPECIES_TORKOAL          }, // Field
    { SPECIES_TORKOAL         , SPECIES_RHYHORN         , SPECIES_TURTONATOR          }, // Field
    { SPECIES_TORKOAL         , SPECIES_SPHEAL          , SPECIES_SQUIRTLE          }, // Field

    // --- #107 GRIMER (Amorphous) as Mother ---
    { SPECIES_GRIMER          , SPECIES_RALTS           , SPECIES_GRIMER           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_GULPIN          , SPECIES_GRIMER           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_SLUGMA          , SPECIES_GOOMY           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_KOFFING         , SPECIES_TRUBBISH           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_CASTFORM        , SPECIES_GRIMER           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_SHUPPET         , SPECIES_GRIMER           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_DUSKULL         , SPECIES_GRIMER           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_CHIMECHO        , SPECIES_GRIMER           }, // Amorphous
    { SPECIES_GRIMER          , SPECIES_WOBBUFFET       , SPECIES_GRIMER           }, // Amorphous

    // --- #109 KOFFING (Amorphous) as Mother ---
    { SPECIES_KOFFING         , SPECIES_RALTS           , SPECIES_KOFFING          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_GULPIN          , SPECIES_KOFFING          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_SLUGMA          , SPECIES_KOFFING          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_GRIMER          , SPECIES_TRUBBISH          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_CASTFORM        , SPECIES_VAROOM          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_SHUPPET         , SPECIES_KOFFING          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_DUSKULL         , SPECIES_KOFFING          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_CHIMECHO        , SPECIES_KOFFING          }, // Amorphous
    { SPECIES_KOFFING         , SPECIES_WOBBUFFET       , SPECIES_KOFFING          }, // Amorphous

    // --- #111 SPOINK (Field) as Mother ---
    { SPECIES_SPOINK          , SPECIES_TORCHIC         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_POOCHYENA       , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_ZIGZAGOON       , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_SEEDOT          , SPECIES_HOPPIP           }, // Field
    { SPECIES_SPOINK          , SPECIES_SLAKOTH         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_WHISMUR         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_SKITTY          , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_MAWILE          , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_ELECTRIKE       , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_WAILMER         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_NUMEL           , SPECIES_TEPIG           }, // Field
    { SPECIES_SPOINK          , SPECIES_TORKOAL         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_SANDSHREW       , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_SPINDA          , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_ZANGOOSE        , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_SEVIPER         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_KECLEON         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_ABSOL           , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_VULPIX          , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_PIKACHU         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_PSYDUCK         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_GIRAFARIG       , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_PHANPY          , SPECIES_LECHONK           }, // Field
    { SPECIES_SPOINK          , SPECIES_RHYHORN         , SPECIES_SPOINK           }, // Field
    { SPECIES_SPOINK          , SPECIES_SPHEAL          , SPECIES_SPOINK           }, // Field

    // --- #113 SANDSHREW (Field) as Mother ---
    { SPECIES_SANDSHREW       , SPECIES_TORCHIC         , SPECIES_CHARMANDER        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_POOCHYENA       , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_ZIGZAGOON       , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SEEDOT          , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SLAKOTH         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_WHISMUR         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SKITTY          , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_MAWILE          , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_ELECTRIKE       , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_WAILMER         , SPECIES_WIGLETT        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_NUMEL           , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_TORKOAL         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SPOINK          , SPECIES_DIGLETT        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SPINDA          , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_ZANGOOSE        , SPECIES_AXEW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SEVIPER         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_KECLEON         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_ABSOL           , SPECIES_CUBONE        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_VULPIX          , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_PIKACHU         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_PSYDUCK         , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_GIRAFARIG       , SPECIES_SANDSHREW        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_PHANPY          , SPECIES_HIPPOPOTAS        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_RHYHORN         , SPECIES_NIDORAN_F        }, // Field
    { SPECIES_SANDSHREW       , SPECIES_SPHEAL          , SPECIES_SANDSHREW        }, // Field

    // --- #115 SPINDA (Field/HumanLike) as Mother ---
    { SPECIES_SPINDA          , SPECIES_TORCHIC         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_POOCHYENA       , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_ZIGZAGOON       , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_SEEDOT          , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_RALTS           , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_SLAKOTH         , SPECIES_KOMALA           }, // Field
    { SPECIES_SPINDA          , SPECIES_ABRA            , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_WHISMUR         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_MAKUHITA        , SPECIES_TEDDIURSA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_SKITTY          , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_SABLEYE         , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_MAWILE          , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_MACHOP          , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_MEDITITE        , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_ELECTRIKE       , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_VOLBEAT         , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_ILLUMISE        , SPECIES_SPINDA           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_WAILMER         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_NUMEL           , SPECIES_DARUMAKA           }, // Field
    { SPECIES_SPINDA          , SPECIES_TORKOAL         , SPECIES_FUECOCO           }, // Field
    { SPECIES_SPINDA          , SPECIES_SPOINK          , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_SANDSHREW       , SPECIES_DROWZEE           }, // Field
    { SPECIES_SPINDA          , SPECIES_CACNEA          , SPECIES_CHESPIN           }, // HumanLike
    { SPECIES_SPINDA          , SPECIES_ZANGOOSE        , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_SEVIPER         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_KECLEON         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_ABSOL           , SPECIES_PANCHAM           }, // Field
    { SPECIES_SPINDA          , SPECIES_VULPIX          , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_PIKACHU         , SPECIES_MINCCINO           }, // Field
    { SPECIES_SPINDA          , SPECIES_PSYDUCK         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_GIRAFARIG       , SPECIES_INDEEDEE           }, // Field
    { SPECIES_SPINDA          , SPECIES_PHANPY          , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_RHYHORN         , SPECIES_SPINDA           }, // Field
    { SPECIES_SPINDA          , SPECIES_SPHEAL          , SPECIES_CUBCHOO           }, // Field

    // --- #116 SKARMORY (Flying) as Mother ---
    { SPECIES_SKARMORY        , SPECIES_TAILLOW         , SPECIES_ROOKIDEE         }, // Flying
    { SPECIES_SKARMORY        , SPECIES_WINGULL         , SPECIES_SKARMORY         }, // Flying
    { SPECIES_SKARMORY        , SPECIES_ZUBAT           , SPECIES_SKARMORY         }, // Flying
    { SPECIES_SKARMORY        , SPECIES_DODUO           , SPECIES_SKARMORY         }, // Flying
    { SPECIES_SKARMORY        , SPECIES_SWABLU          , SPECIES_SKARMORY         }, // Flying
    { SPECIES_SKARMORY        , SPECIES_NATU            , SPECIES_SKARMORY         }, // Flying

    // --- #117 TRAPINCH (Bug/Dragon) as Mother ---
    { SPECIES_TRAPINCH        , SPECIES_TREECKO         , SPECIES_TRAPINCH         }, // Dragon
    { SPECIES_TRAPINCH        , SPECIES_WURMPLE         , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_SURSKIT         , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_NINCADA         , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_MAGIKARP        , SPECIES_TRAPINCH         }, // Dragon
    { SPECIES_TRAPINCH        , SPECIES_VOLBEAT         , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_ILLUMISE        , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_SWABLU          , SPECIES_TRAPINCH         }, // Dragon
    { SPECIES_TRAPINCH        , SPECIES_SEVIPER         , SPECIES_TOTODILE         }, // Dragon
    { SPECIES_TRAPINCH        , SPECIES_ANORITH         , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_FEEBAS          , SPECIES_TRAPINCH         }, // Dragon
    { SPECIES_TRAPINCH        , SPECIES_PINSIR          , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_HERACROSS       , SPECIES_TRAPINCH         }, // Bug
    { SPECIES_TRAPINCH        , SPECIES_HORSEA          , SPECIES_TRAPINCH         }, // Dragon
    { SPECIES_TRAPINCH        , SPECIES_BAGON           , SPECIES_TRAPINCH         }, // Dragon

    // --- #120 CACNEA (Grass/HumanLike) as Mother ---
    { SPECIES_CACNEA          , SPECIES_LOTAD           , SPECIES_QWILFISH           }, // Grass
    { SPECIES_CACNEA          , SPECIES_SEEDOT          , SPECIES_CAPSAKID           }, // Grass
    { SPECIES_CACNEA          , SPECIES_RALTS           , SPECIES_BOUNSWEET           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_SHROOMISH       , SPECIES_CACNEA           }, // Grass
    { SPECIES_CACNEA          , SPECIES_ABRA            , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_MAKUHITA        , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_SABLEYE         , SPECIES_DHELMISE           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_MACHOP          , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_MEDITITE        , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_VOLBEAT         , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_ILLUMISE        , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_ODDISH          , SPECIES_CARNIVINE           }, // Grass
    { SPECIES_CACNEA          , SPECIES_ROSELIA         , SPECIES_MARACTUS           }, // Grass
    { SPECIES_CACNEA          , SPECIES_SPINDA          , SPECIES_CACNEA           }, // HumanLike
    { SPECIES_CACNEA          , SPECIES_TROPIUS         , SPECIES_CACNEA           }, // Grass

    // --- #122 SWABLU (Flying/Dragon) as Mother ---
    { SPECIES_SWABLU          , SPECIES_TREECKO         , SPECIES_COTTONEE           }, // Dragon
    { SPECIES_SWABLU          , SPECIES_TAILLOW         , SPECIES_PIKIPEK           }, // Flying
    { SPECIES_SWABLU          , SPECIES_WINGULL         , SPECIES_SWABLU           }, // Flying
    { SPECIES_SWABLU          , SPECIES_MAGIKARP        , SPECIES_SWABLU           }, // Dragon
    { SPECIES_SWABLU          , SPECIES_ZUBAT           , SPECIES_WOOBAT           }, // Flying
    { SPECIES_SWABLU          , SPECIES_DODUO           , SPECIES_SWABLU           }, // Flying
    { SPECIES_SWABLU          , SPECIES_SKARMORY        , SPECIES_SWABLU           }, // Flying
    { SPECIES_SWABLU          , SPECIES_TRAPINCH        , SPECIES_SWABLU           }, // Dragon
    { SPECIES_SWABLU          , SPECIES_SEVIPER         , SPECIES_SWABLU           }, // Dragon
    { SPECIES_SWABLU          , SPECIES_FEEBAS          , SPECIES_DRAMPA           }, // Dragon
    { SPECIES_SWABLU          , SPECIES_NATU            , SPECIES_SWABLU           }, // Flying
    { SPECIES_SWABLU          , SPECIES_HORSEA          , SPECIES_SWABLU           }, // Dragon
    { SPECIES_SWABLU          , SPECIES_BAGON           , SPECIES_WOOLOO           }, // Dragon

    // --- #124 ZANGOOSE (Field) as Mother ---
    { SPECIES_ZANGOOSE        , SPECIES_TORCHIC         , SPECIES_MAGMAR         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_POOCHYENA       , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_ZIGZAGOON       , SPECIES_YUNGOOS         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SEEDOT          , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SLAKOTH         , SPECIES_ORANGURU         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_WHISMUR         , SPECIES_JYNX         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SKITTY          , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_MAWILE          , SPECIES_MR_MIME         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_ELECTRIKE       , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_WAILMER         , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_NUMEL           , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_TORKOAL         , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SPOINK          , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SANDSHREW       , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SPINDA          , SPECIES_STUFFUL         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SEVIPER         , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_KECLEON         , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_ABSOL           , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_VULPIX          , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_PIKACHU         , SPECIES_ELECTABUZZ         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_PSYDUCK         , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_GIRAFARIG       , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_PHANPY          , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_RHYHORN         , SPECIES_ZANGOOSE         }, // Field
    { SPECIES_ZANGOOSE        , SPECIES_SPHEAL          , SPECIES_ZANGOOSE         }, // Field

    // --- #125 SEVIPER (Field/Dragon) as Mother ---
    { SPECIES_SEVIPER         , SPECIES_TREECKO         , SPECIES_SNIVY          }, // Dragon
    { SPECIES_SEVIPER         , SPECIES_TORCHIC         , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_POOCHYENA       , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_ZIGZAGOON       , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_SEEDOT          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_SLAKOTH         , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_WHISMUR         , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_MAGIKARP        , SPECIES_SEVIPER          }, // Dragon
    { SPECIES_SEVIPER         , SPECIES_SKITTY          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_MAWILE          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_ELECTRIKE       , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_WAILMER         , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_NUMEL           , SPECIES_SILICOBRA          }, // Field
    { SPECIES_SEVIPER         , SPECIES_TORKOAL         , SPECIES_SEVIPER         }, // Field
    { SPECIES_SEVIPER         , SPECIES_SPOINK          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_SANDSHREW       , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_SPINDA          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_TRAPINCH        , SPECIES_SEVIPER          }, // Dragon
    { SPECIES_SEVIPER         , SPECIES_SWABLU          , SPECIES_SEVIPER          }, // Dragon
    { SPECIES_SEVIPER         , SPECIES_ZANGOOSE        , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_FEEBAS          , SPECIES_SEVIPER          }, // Dragon
    { SPECIES_SEVIPER         , SPECIES_KECLEON         , SPECIES_EKANS          }, // Field
    { SPECIES_SEVIPER         , SPECIES_ABSOL           , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_VULPIX          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_PIKACHU         , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_PSYDUCK         , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_GIRAFARIG       , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_PHANPY          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_RHYHORN         , SPECIES_SANDILE          }, // Field
    { SPECIES_SEVIPER         , SPECIES_SPHEAL          , SPECIES_SEVIPER          }, // Field
    { SPECIES_SEVIPER         , SPECIES_HORSEA          , SPECIES_DRATINI          }, // Dragon
    { SPECIES_SEVIPER         , SPECIES_BAGON           , SPECIES_SEVIPER          }, // Dragon

    // --- #128 BARBOACH (Water2) as Mother ---
    { SPECIES_BARBOACH        , SPECIES_GOLDEEN         , SPECIES_TYMPOLE         }, // Water2
    { SPECIES_BARBOACH        , SPECIES_MAGIKARP        , SPECIES_BARBOACH         }, // Water2
    { SPECIES_BARBOACH        , SPECIES_CARVANHA        , SPECIES_ARROKUDA         }, // Water2
    { SPECIES_BARBOACH        , SPECIES_WAILMER         , SPECIES_BARBOACH         }, // Water2
    { SPECIES_BARBOACH        , SPECIES_RELICANTH       , SPECIES_BARBOACH         }, // Water2
    { SPECIES_BARBOACH        , SPECIES_CHINCHOU        , SPECIES_TYNAMO         }, // Water2
    { SPECIES_BARBOACH        , SPECIES_LUVDISC         , SPECIES_BARBOACH         }, // Water2

    // --- #130 CORPHISH (Water1/Water3) as Mother ---
    { SPECIES_CORPHISH        , SPECIES_MUDKIP          , SPECIES_CORPHISH         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_LOTAD           , SPECIES_CORPHISH         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_WINGULL         , SPECIES_GLIGAR         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_SURSKIT         , SPECIES_DWEBBLE         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_MARILL          , SPECIES_CLAUNCHER         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_TENTACOOL       , SPECIES_CORPHISH         }, // Water3
    { SPECIES_CORPHISH        , SPECIES_LILEEP          , SPECIES_CORPHISH         }, // Water3
    { SPECIES_CORPHISH        , SPECIES_ANORITH         , SPECIES_KRABBY         }, // Water3
    { SPECIES_CORPHISH        , SPECIES_FEEBAS          , SPECIES_CORPHISH         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_PSYDUCK         , SPECIES_CORPHISH         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_SPHEAL          , SPECIES_CRABRAWLER         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_CLAMPERL        , SPECIES_CORPHISH         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_RELICANTH       , SPECIES_KLAWF         }, // Water1
    { SPECIES_CORPHISH        , SPECIES_CORSOLA         , SPECIES_CORPHISH         }, // Water1/Water3
    { SPECIES_CORPHISH        , SPECIES_HORSEA          , SPECIES_CORPHISH         }, // Water1

    // --- #134 LILEEP (Water3) as Mother ---
    { SPECIES_LILEEP          , SPECIES_TENTACOOL       , SPECIES_LILEEP           }, // Water3
    { SPECIES_LILEEP          , SPECIES_CORPHISH        , SPECIES_LILEEP           }, // Water3
    { SPECIES_LILEEP          , SPECIES_ANORITH         , SPECIES_LILEEP           }, // Water3
    { SPECIES_LILEEP          , SPECIES_CORSOLA         , SPECIES_BINACLE           }, // Water3

    // --- #136 ANORITH (Water3/Bug) as Mother ---
    { SPECIES_ANORITH         , SPECIES_WURMPLE         , SPECIES_ANORITH          }, // Bug
    { SPECIES_ANORITH         , SPECIES_SURSKIT         , SPECIES_SIZZLIPEDE          }, // Bug
    { SPECIES_ANORITH         , SPECIES_NINCADA         , SPECIES_FOMANTIS          }, // Bug
    { SPECIES_ANORITH         , SPECIES_TENTACOOL       , SPECIES_ANORITH          }, // Water3
    { SPECIES_ANORITH         , SPECIES_VOLBEAT         , SPECIES_ANORITH          }, // Bug
    { SPECIES_ANORITH         , SPECIES_ILLUMISE        , SPECIES_ANORITH          }, // Bug
    { SPECIES_ANORITH         , SPECIES_TRAPINCH        , SPECIES_ANORITH          }, // Bug
    { SPECIES_ANORITH         , SPECIES_CORPHISH        , SPECIES_ANORITH          }, // Water3
    { SPECIES_ANORITH         , SPECIES_LILEEP          , SPECIES_ANORITH          }, // Water3
    { SPECIES_ANORITH         , SPECIES_PINSIR          , SPECIES_ANORITH          }, // Bug
    { SPECIES_ANORITH         , SPECIES_HERACROSS       , SPECIES_ANORITH          }, // Bug
    { SPECIES_ANORITH         , SPECIES_CORSOLA         , SPECIES_ANORITH          }, // Water3

    // --- #139 JIGGLYPUFF (Fairy) as Mother ---
    { SPECIES_JIGGLYPUFF      , SPECIES_SHROOMISH       , SPECIES_JIGGLYPUFF       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_MARILL          , SPECIES_JIGGLYPUFF       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_SKITTY          , SPECIES_JIGGLYPUFF       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_MAWILE          , SPECIES_HATENNA       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_PLUSLE          , SPECIES_JIGGLYPUFF       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_MINUN           , SPECIES_TOGEPI       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_ROSELIA         , SPECIES_JIGGLYPUFF       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_CASTFORM        , SPECIES_CLEFAIRY       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_PIKACHU         , SPECIES_DEDENNE       }, // Fairy
    { SPECIES_JIGGLYPUFF      , SPECIES_SNORUNT         , SPECIES_JIGGLYPUFF       }, // Fairy

    // --- #141 FEEBAS (Water1/Dragon) as Mother ---
    { SPECIES_FEEBAS          , SPECIES_TREECKO         , SPECIES_FEEBAS           }, // Dragon
    { SPECIES_FEEBAS          , SPECIES_MUDKIP          , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_LOTAD           , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_WINGULL         , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_SURSKIT         , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_MAGIKARP        , SPECIES_WISHIWASHI           }, // Dragon
    { SPECIES_FEEBAS          , SPECIES_MARILL          , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_TRAPINCH        , SPECIES_FEEBAS           }, // Dragon
    { SPECIES_FEEBAS          , SPECIES_SWABLU          , SPECIES_FEEBAS           }, // Dragon
    { SPECIES_FEEBAS          , SPECIES_SEVIPER         , SPECIES_FEEBAS           }, // Dragon
    { SPECIES_FEEBAS          , SPECIES_CORPHISH        , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_PSYDUCK         , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_SPHEAL          , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_CLAMPERL        , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_RELICANTH       , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_CORSOLA         , SPECIES_FEEBAS           }, // Water1
    { SPECIES_FEEBAS          , SPECIES_HORSEA          , SPECIES_FEEBAS           }, // Water1/Dragon
    { SPECIES_FEEBAS          , SPECIES_BAGON           , SPECIES_FEEBAS           }, // Dragon

    // --- #143 CASTFORM (Fairy/Amorphous) as Mother ---
    { SPECIES_CASTFORM        , SPECIES_RALTS           , SPECIES_ELGYEM         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_SHROOMISH       , SPECIES_CASTFORM         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_MARILL          , SPECIES_CASTFORM         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_SKITTY          , SPECIES_TYPE_NULL         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_MAWILE          , SPECIES_KLINK         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_PLUSLE          , SPECIES_ROTOM         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_MINUN           , SPECIES_ROTOM         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_ROSELIA         , SPECIES_CASTFORM         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_GULPIN          , SPECIES_CASTFORM         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_SLUGMA          , SPECIES_CASTFORM         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_GRIMER          , SPECIES_SINISTEA         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_KOFFING         , SPECIES_CASTFORM         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_JIGGLYPUFF      , SPECIES_MILCERY         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_SHUPPET         , SPECIES_SOLOSIS         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_DUSKULL         , SPECIES_SPIRITOMB         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_CHIMECHO        , SPECIES_PORYGON         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_PIKACHU         , SPECIES_CASTFORM         }, // Fairy
    { SPECIES_CASTFORM        , SPECIES_WOBBUFFET       , SPECIES_CASTFORM         }, // Amorphous
    { SPECIES_CASTFORM        , SPECIES_SNORUNT         , SPECIES_CARBINK         }, // Fairy

    // --- #146 KECLEON (Field) as Mother ---
    { SPECIES_KECLEON         , SPECIES_TORCHIC         , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_POOCHYENA       , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_ZIGZAGOON       , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_SEEDOT          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_SLAKOTH         , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_WHISMUR         , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_SKITTY          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_MAWILE          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_ELECTRIKE       , SPECIES_HELIOPTILE          }, // Field
    { SPECIES_KECLEON         , SPECIES_WAILMER         , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_NUMEL           , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_TORKOAL         , SPECIES_SALANDIT          }, // Field
    { SPECIES_KECLEON         , SPECIES_SPOINK          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_SANDSHREW       , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_SPINDA          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_ZANGOOSE        , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_SEVIPER         , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_ABSOL           , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_VULPIX          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_PIKACHU         , SPECIES_TOXEL          }, // Field
    { SPECIES_KECLEON         , SPECIES_PSYDUCK         , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_GIRAFARIG       , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_PHANPY          , SPECIES_KECLEON          }, // Field
    { SPECIES_KECLEON         , SPECIES_RHYHORN         , SPECIES_TYRUNT          }, // Field
    { SPECIES_KECLEON         , SPECIES_SPHEAL          , SPECIES_KECLEON          }, // Field

    // --- #147 SHUPPET (Amorphous) as Mother ---
    { SPECIES_SHUPPET         , SPECIES_RALTS           , SPECIES_MIMIKYU          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_GULPIN          , SPECIES_SHUPPET          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_SLUGMA          , SPECIES_SHUPPET          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_GRIMER          , SPECIES_SHUPPET          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_KOFFING         , SPECIES_SHUPPET          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_CASTFORM        , SPECIES_UNOWN          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_DUSKULL         , SPECIES_YAMASK          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_CHIMECHO        , SPECIES_MISDREAVUS          }, // Amorphous
    { SPECIES_SHUPPET         , SPECIES_WOBBUFFET       , SPECIES_PHANTUMP          }, // Amorphous

    // --- #149 DUSKULL (Amorphous) as Mother ---
    { SPECIES_DUSKULL         , SPECIES_RALTS           , SPECIES_DUSKULL          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_GULPIN          , SPECIES_GIMMIGHOUL          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_SLUGMA          , SPECIES_LITWICK          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_GRIMER          , SPECIES_GASTLY          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_KOFFING         , SPECIES_DUSKULL          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_CASTFORM        , SPECIES_GOLETT          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_SHUPPET         , SPECIES_YAMASK          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_CHIMECHO        , SPECIES_DUSKULL          }, // Amorphous
    { SPECIES_DUSKULL         , SPECIES_WOBBUFFET       , SPECIES_DUSKULL          }, // Amorphous

    // --- #152 TROPIUS (Monster/Grass) as Mother ---
    { SPECIES_TROPIUS         , SPECIES_TREECKO         , SPECIES_CHIKORITA          }, // Monster
    { SPECIES_TROPIUS         , SPECIES_MUDKIP          , SPECIES_AMAURA          }, // Monster
    { SPECIES_TROPIUS         , SPECIES_LOTAD           , SPECIES_TROPIUS          }, // Grass
    { SPECIES_TROPIUS         , SPECIES_SEEDOT          , SPECIES_DEINO          }, // Grass
    { SPECIES_TROPIUS         , SPECIES_SHROOMISH       , SPECIES_TROPIUS          }, // Grass
    { SPECIES_TROPIUS         , SPECIES_WHISMUR         , SPECIES_TROPIUS          }, // Monster
    { SPECIES_TROPIUS         , SPECIES_ARON            , SPECIES_TROPIUS          }, // Monster
    { SPECIES_TROPIUS         , SPECIES_ODDISH          , SPECIES_TROPIUS          }, // Grass
    { SPECIES_TROPIUS         , SPECIES_ROSELIA         , SPECIES_TROPIUS          }, // Grass
    { SPECIES_TROPIUS         , SPECIES_CACNEA          , SPECIES_TROPIUS          }, // Grass
    { SPECIES_TROPIUS         , SPECIES_RHYHORN         , SPECIES_ARCHEN          }, // Monster

    // --- #154 CHIMECHO (Amorphous) as Mother ---
    { SPECIES_CHIMECHO        , SPECIES_RALTS           , SPECIES_CHIMECHO         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_GULPIN          , SPECIES_CHIMECHO         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_SLUGMA          , SPECIES_CHIMECHO         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_GRIMER          , SPECIES_CHIMECHO         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_KOFFING         , SPECIES_CHIMECHO         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_CASTFORM        , SPECIES_FLITTLE         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_SHUPPET         , SPECIES_DRIFLOON         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_DUSKULL         , SPECIES_CHIMECHO         }, // Amorphous
    { SPECIES_CHIMECHO        , SPECIES_WOBBUFFET       , SPECIES_BRONZOR         }, // Amorphous

    // --- #155 ABSOL (Field) as Mother ---
    { SPECIES_ABSOL           , SPECIES_TORCHIC         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_POOCHYENA       , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_ZIGZAGOON       , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SEEDOT          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SLAKOTH         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_WHISMUR         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SKITTY          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_MAWILE          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_ELECTRIKE       , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_WAILMER         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_NUMEL           , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_TORKOAL         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SPOINK          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SANDSHREW       , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SPINDA          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_ZANGOOSE        , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SEVIPER         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_KECLEON         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_VULPIX          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_PIKACHU         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_PSYDUCK         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_GIRAFARIG       , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_PHANPY          , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_RHYHORN         , SPECIES_ABSOL            }, // Field
    { SPECIES_ABSOL           , SPECIES_SPHEAL          , SPECIES_ABSOL            }, // Field

    // --- #156 VULPIX (Field) as Mother ---
    { SPECIES_VULPIX          , SPECIES_TORCHIC         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_POOCHYENA       , SPECIES_NICKIT           }, // Field
    { SPECIES_VULPIX          , SPECIES_ZIGZAGOON       , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SEEDOT          , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SLAKOTH         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_WHISMUR         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SKITTY          , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_MAWILE          , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_ELECTRIKE       , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_WAILMER         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_NUMEL           , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_TORKOAL         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SPOINK          , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SANDSHREW       , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SPINDA          , SPECIES_FENNEKIN           }, // Field
    { SPECIES_VULPIX          , SPECIES_ZANGOOSE        , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SEVIPER         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_KECLEON         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_ABSOL           , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_PIKACHU         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_PSYDUCK         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_GIRAFARIG       , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_PHANPY          , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_RHYHORN         , SPECIES_VULPIX           }, // Field
    { SPECIES_VULPIX          , SPECIES_SPHEAL          , SPECIES_VULPIX           }, // Field

    // --- #158 PIKACHU (Field/Fairy) as Mother ---
    { SPECIES_PIKACHU         , SPECIES_TORCHIC         , SPECIES_CYNDAQUIL          }, // Field
    { SPECIES_PIKACHU         , SPECIES_POOCHYENA       , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_ZIGZAGOON       , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SEEDOT          , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SHROOMISH       , SPECIES_PIKACHU          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_SLAKOTH         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_WHISMUR         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_MARILL          , SPECIES_PIKACHU          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_SKITTY          , SPECIES_PIKACHU          }, // Field/Fairy
    { SPECIES_PIKACHU         , SPECIES_MAWILE          , SPECIES_PIKACHU          }, // Field/Fairy
    { SPECIES_PIKACHU         , SPECIES_ELECTRIKE       , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_PLUSLE          , SPECIES_DEDENNE          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_MINUN           , SPECIES_DEDENNE          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_ROSELIA         , SPECIES_PIKACHU          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_WAILMER         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_NUMEL           , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_TORKOAL         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SPOINK          , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SANDSHREW       , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SPINDA          , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_ZANGOOSE        , SPECIES_PAWMI          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SEVIPER         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_JIGGLYPUFF      , SPECIES_TOGEDEMARU          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_CASTFORM        , SPECIES_PIKACHU          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_KECLEON         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_ABSOL           , SPECIES_MORPEKO          }, // Field
    { SPECIES_PIKACHU         , SPECIES_VULPIX          , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_PSYDUCK         , SPECIES_EMOLGA          }, // Field
    { SPECIES_PIKACHU         , SPECIES_GIRAFARIG       , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_PHANPY          , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_RHYHORN         , SPECIES_PIKACHU          }, // Field
    { SPECIES_PIKACHU         , SPECIES_SNORUNT         , SPECIES_PIKACHU          }, // Fairy
    { SPECIES_PIKACHU         , SPECIES_SPHEAL          , SPECIES_PIKACHU          }, // Field

    // --- #160 PSYDUCK (Water1/Field) as Mother ---
    { SPECIES_PSYDUCK         , SPECIES_TORCHIC         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_MUDKIP          , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_POOCHYENA       , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_ZIGZAGOON       , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_LOTAD           , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_SEEDOT          , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_WINGULL         , SPECIES_DUCKLETT          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_SURSKIT         , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_SLAKOTH         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_WHISMUR         , SPECIES_CRAMORANT          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_MARILL          , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_SKITTY          , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_MAWILE          , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_ELECTRIKE       , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_WAILMER         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_NUMEL           , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_TORKOAL         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_SPOINK          , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_SANDSHREW       , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_SPINDA          , SPECIES_DELIBIRD          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_ZANGOOSE        , SPECIES_QUAXLY          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_SEVIPER         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_CORPHISH        , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_FEEBAS          , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_KECLEON         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_ABSOL           , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_VULPIX          , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_PIKACHU         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_GIRAFARIG       , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_PHANPY          , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_RHYHORN         , SPECIES_PSYDUCK          }, // Field
    { SPECIES_PSYDUCK         , SPECIES_SPHEAL          , SPECIES_PSYDUCK          }, // Water1/Field
    { SPECIES_PSYDUCK         , SPECIES_CLAMPERL        , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_RELICANTH       , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_CORSOLA         , SPECIES_PSYDUCK          }, // Water1
    { SPECIES_PSYDUCK         , SPECIES_HORSEA          , SPECIES_PSYDUCK          }, // Water1

    // --- #163 WOBBUFFET (Amorphous) as Mother ---
    { SPECIES_WOBBUFFET       , SPECIES_RALTS           , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_GULPIN          , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_SLUGMA          , SPECIES_ORTHWORM        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_GRIMER          , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_KOFFING         , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_CASTFORM        , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_SHUPPET         , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_DUSKULL         , SPECIES_WOBBUFFET        }, // Amorphous
    { SPECIES_WOBBUFFET       , SPECIES_CHIMECHO        , SPECIES_WOBBUFFET        }, // Amorphous

    // --- #165 NATU (Flying) as Mother ---
    { SPECIES_NATU            , SPECIES_TAILLOW         , SPECIES_PIDOVE             }, // Flying
    { SPECIES_NATU            , SPECIES_WINGULL         , SPECIES_NATU             }, // Flying
    { SPECIES_NATU            , SPECIES_ZUBAT           , SPECIES_ORICORIO             }, // Flying
    { SPECIES_NATU            , SPECIES_DODUO           , SPECIES_HOOTHOOT             }, // Flying
    { SPECIES_NATU            , SPECIES_SKARMORY        , SPECIES_NATU             }, // Flying
    { SPECIES_NATU            , SPECIES_SWABLU          , SPECIES_SIGILYPH             }, // Flying

    // --- #167 GIRAFARIG (Field) as Mother ---
    { SPECIES_GIRAFARIG       , SPECIES_TORCHIC         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_POOCHYENA       , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_ZIGZAGOON       , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SEEDOT          , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SLAKOTH         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_WHISMUR         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SKITTY          , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_MAWILE          , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_ELECTRIKE       , SPECIES_BLITZLE        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_WAILMER         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_NUMEL           , SPECIES_PONYTA        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_TORKOAL         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SPOINK          , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SANDSHREW       , SPECIES_MUDBRAY        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SPINDA          , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_ZANGOOSE        , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SEVIPER         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_KECLEON         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_ABSOL           , SPECIES_STANTLER        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_VULPIX          , SPECIES_DEERLING        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_PIKACHU         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_PSYDUCK         , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_PHANPY          , SPECIES_GIRAFARIG        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_RHYHORN         , SPECIES_BOUFFALANT        }, // Field
    { SPECIES_GIRAFARIG       , SPECIES_SPHEAL          , SPECIES_GIRAFARIG        }, // Field

    // --- #169 PHANPY (Field) as Mother ---
    { SPECIES_PHANPY          , SPECIES_TORCHIC         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_POOCHYENA       , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_ZIGZAGOON       , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_SEEDOT          , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_SLAKOTH         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_WHISMUR         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_SKITTY          , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_MAWILE          , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_ELECTRIKE       , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_WAILMER         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_NUMEL           , SPECIES_HIPPOPOTAS           }, // Field
    { SPECIES_PHANPY          , SPECIES_TORKOAL         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_SPOINK          , SPECIES_SWINUB           }, // Field
    { SPECIES_PHANPY          , SPECIES_SANDSHREW       , SPECIES_DRILBUR           }, // Field
    { SPECIES_PHANPY          , SPECIES_SPINDA          , SPECIES_MUNNA           }, // Field
    { SPECIES_PHANPY          , SPECIES_ZANGOOSE        , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_SEVIPER         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_KECLEON         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_ABSOL           , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_VULPIX          , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_PIKACHU         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_PSYDUCK         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_GIRAFARIG       , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_RHYHORN         , SPECIES_PHANPY           }, // Field
    { SPECIES_PHANPY          , SPECIES_SPHEAL          , SPECIES_PHANPY           }, // Field

    // --- #171 PINSIR (Bug) as Mother ---
    { SPECIES_PINSIR          , SPECIES_WURMPLE         , SPECIES_PINSIR           }, // Bug
    { SPECIES_PINSIR          , SPECIES_SURSKIT         , SPECIES_PINSIR           }, // Bug
    { SPECIES_PINSIR          , SPECIES_NINCADA         , SPECIES_VENIPEDE           }, // Bug
    { SPECIES_PINSIR          , SPECIES_VOLBEAT         , SPECIES_PINSIR           }, // Bug
    { SPECIES_PINSIR          , SPECIES_ILLUMISE        , SPECIES_PINSIR           }, // Bug
    { SPECIES_PINSIR          , SPECIES_TRAPINCH        , SPECIES_DURANT           }, // Bug
    { SPECIES_PINSIR          , SPECIES_ANORITH         , SPECIES_PINSIR           }, // Bug
    { SPECIES_PINSIR          , SPECIES_HERACROSS       , SPECIES_SCYTHER           }, // Bug

    // --- #172 HERACROSS (Bug) as Mother ---
    { SPECIES_HERACROSS       , SPECIES_WURMPLE         , SPECIES_FALINKS        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_SURSKIT         , SPECIES_HERACROSS        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_NINCADA         , SPECIES_SHELMET        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_VOLBEAT         , SPECIES_HERACROSS        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_ILLUMISE        , SPECIES_HERACROSS        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_TRAPINCH        , SPECIES_YANMA        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_ANORITH         , SPECIES_HERACROSS        }, // Bug
    { SPECIES_HERACROSS       , SPECIES_PINSIR          , SPECIES_SCYTHER        }, // Bug

    // --- #173 RHYHORN (Monster/Field) as Mother ---
    { SPECIES_RHYHORN         , SPECIES_TREECKO         , SPECIES_RHYHORN          }, // Monster
    { SPECIES_RHYHORN         , SPECIES_TORCHIC         , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_MUDKIP          , SPECIES_RHYHORN          }, // Monster
    { SPECIES_RHYHORN         , SPECIES_POOCHYENA       , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_ZIGZAGOON       , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SEEDOT          , SPECIES_SUDOWOODO          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SLAKOTH         , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_WHISMUR         , SPECIES_RHYHORN          }, // Monster/Field
    { SPECIES_RHYHORN         , SPECIES_SKITTY          , SPECIES_NACLI          }, // Field
    { SPECIES_RHYHORN         , SPECIES_MAWILE          , SPECIES_DURALUDON          }, // Field
    { SPECIES_RHYHORN         , SPECIES_ARON            , SPECIES_RHYHORN          }, // Monster
    { SPECIES_RHYHORN         , SPECIES_ELECTRIKE       , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_WAILMER         , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_NUMEL           , SPECIES_SANDYGAST          }, // Field
    { SPECIES_RHYHORN         , SPECIES_TORKOAL         , SPECIES_ROLYCOLY          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SPOINK          , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SANDSHREW       , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SPINDA          , SPECIES_STONJOURNER          }, // Field
    { SPECIES_RHYHORN         , SPECIES_ZANGOOSE        , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SEVIPER         , SPECIES_ONIX          }, // Field
    { SPECIES_RHYHORN         , SPECIES_KECLEON         , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_TROPIUS         , SPECIES_AERODACTYL          }, // Monster
    { SPECIES_RHYHORN         , SPECIES_ABSOL           , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_VULPIX          , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_PIKACHU         , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_PSYDUCK         , SPECIES_RHYHORN          }, // Field
    { SPECIES_RHYHORN         , SPECIES_GIRAFARIG       , SPECIES_TAUROS          }, // Field
    { SPECIES_RHYHORN         , SPECIES_PHANPY          , SPECIES_CUFANT          }, // Field
    { SPECIES_RHYHORN         , SPECIES_SPHEAL          , SPECIES_RHYHORN          }, // Field

    // --- #175 SNORUNT (Fairy/Mineral) as Mother ---
    { SPECIES_SNORUNT         , SPECIES_SHROOMISH       , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_MARILL          , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_GEODUDE         , SPECIES_CRYOGONAL          }, // Mineral
    { SPECIES_SNORUNT         , SPECIES_NOSEPASS        , SPECIES_BERGMITE          }, // Mineral
    { SPECIES_SNORUNT         , SPECIES_SKITTY          , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_MAWILE          , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_PLUSLE          , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_MINUN           , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_ROSELIA         , SPECIES_SNOVER          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_JIGGLYPUFF      , SPECIES_SNORUNT          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_CASTFORM        , SPECIES_VANILLITE          }, // Fairy
    { SPECIES_SNORUNT         , SPECIES_PIKACHU         , SPECIES_SNORUNT          }, // Fairy

    // --- #178 SPHEAL (Water1/Field) as Mother ---
    { SPECIES_SPHEAL          , SPECIES_TORCHIC         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_MUDKIP          , SPECIES_POPPLIO           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_POOCHYENA       , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_ZIGZAGOON       , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_LOTAD           , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_SEEDOT          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_WINGULL         , SPECIES_MANTINE           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_SURSKIT         , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_SLAKOTH         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_WHISMUR         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_MARILL          , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_SKITTY          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_MAWILE          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_ELECTRIKE       , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_WAILMER         , SPECIES_CETODDLE           }, // Field
    { SPECIES_SPHEAL          , SPECIES_NUMEL           , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_TORKOAL         , SPECIES_TIRTOUGA           }, // Field
    { SPECIES_SPHEAL          , SPECIES_SPOINK          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_SANDSHREW       , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_SPINDA          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_ZANGOOSE        , SPECIES_SEEL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_SEVIPER         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_CORPHISH        , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_FEEBAS          , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_KECLEON         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_ABSOL           , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_VULPIX          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_PIKACHU         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_PSYDUCK         , SPECIES_SPHEAL           }, // Water1/Field
    { SPECIES_SPHEAL          , SPECIES_GIRAFARIG       , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_PHANPY          , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_RHYHORN         , SPECIES_SPHEAL           }, // Field
    { SPECIES_SPHEAL          , SPECIES_CLAMPERL        , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_RELICANTH       , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_CORSOLA         , SPECIES_SPHEAL           }, // Water1
    { SPECIES_SPHEAL          , SPECIES_HORSEA          , SPECIES_SPHEAL           }, // Water1

    // --- #181 CLAMPERL (Water1) as Mother ---
    { SPECIES_CLAMPERL        , SPECIES_MUDKIP          , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_LOTAD           , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_WINGULL         , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_SURSKIT         , SPECIES_SHUCKLE         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_MARILL          , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_CORPHISH        , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_FEEBAS          , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_PSYDUCK         , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_SPHEAL          , SPECIES_CLAMPERL         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_RELICANTH       , SPECIES_KABUTO         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_CORSOLA         , SPECIES_SHELLDER         }, // Water1
    { SPECIES_CLAMPERL        , SPECIES_HORSEA          , SPECIES_OMANYTE         }, // Water1

    // --- #184 RELICANTH (Water1/Water2) as Mother ---
    { SPECIES_RELICANTH       , SPECIES_MUDKIP          , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_LOTAD           , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_WINGULL         , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_SURSKIT         , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_GOLDEEN         , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_MAGIKARP        , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_MARILL          , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_CARVANHA        , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_WAILMER         , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_BARBOACH        , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_CORPHISH        , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_FEEBAS          , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_PSYDUCK         , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_SPHEAL          , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_CLAMPERL        , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_CORSOLA         , SPECIES_RELICANTH        }, // Water1
    { SPECIES_RELICANTH       , SPECIES_CHINCHOU        , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_LUVDISC         , SPECIES_RELICANTH        }, // Water2
    { SPECIES_RELICANTH       , SPECIES_HORSEA          , SPECIES_RELICANTH        }, // Water1

    // --- #185 CORSOLA (Water1/Water3) as Mother ---
    { SPECIES_CORSOLA         , SPECIES_MUDKIP          , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_LOTAD           , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_WINGULL         , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_SURSKIT         , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_MARILL          , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_TENTACOOL       , SPECIES_MAREANIE          }, // Water3
    { SPECIES_CORSOLA         , SPECIES_CORPHISH        , SPECIES_CORSOLA          }, // Water1/Water3
    { SPECIES_CORSOLA         , SPECIES_LILEEP          , SPECIES_CORSOLA_GALAR          }, // Water3
    { SPECIES_CORSOLA         , SPECIES_ANORITH         , SPECIES_CORSOLA          }, // Water3
    { SPECIES_CORSOLA         , SPECIES_FEEBAS          , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_PSYDUCK         , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_SPHEAL          , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_CLAMPERL        , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_RELICANTH       , SPECIES_CORSOLA          }, // Water1
    { SPECIES_CORSOLA         , SPECIES_HORSEA          , SPECIES_CORSOLA          }, // Water1

    // --- #187 CHINCHOU (Water2) as Mother ---
    { SPECIES_CHINCHOU        , SPECIES_GOLDEEN         , SPECIES_FINIZEN         }, // Water2
    { SPECIES_CHINCHOU        , SPECIES_MAGIKARP        , SPECIES_CHINCHOU         }, // Water2
    { SPECIES_CHINCHOU        , SPECIES_CARVANHA        , SPECIES_CHINCHOU         }, // Water2
    { SPECIES_CHINCHOU        , SPECIES_WAILMER         , SPECIES_FRILLISH         }, // Water2
    { SPECIES_CHINCHOU        , SPECIES_BARBOACH        , SPECIES_CHINCHOU         }, // Water2
    { SPECIES_CHINCHOU        , SPECIES_RELICANTH       , SPECIES_CHINCHOU         }, // Water2
    { SPECIES_CHINCHOU        , SPECIES_LUVDISC         , SPECIES_FINNEON         }, // Water2

    // --- #189 LUVDISC (Water2) as Mother ---
    { SPECIES_LUVDISC         , SPECIES_GOLDEEN         , SPECIES_ALOMOMOLA          }, // Water2
    { SPECIES_LUVDISC         , SPECIES_MAGIKARP        , SPECIES_FINNEON          }, // Water2
    { SPECIES_LUVDISC         , SPECIES_CARVANHA        , SPECIES_BRUXISH          }, // Water2
    { SPECIES_LUVDISC         , SPECIES_WAILMER         , SPECIES_LUVDISC          }, // Water2
    { SPECIES_LUVDISC         , SPECIES_BARBOACH        , SPECIES_LUVDISC          }, // Water2
    { SPECIES_LUVDISC         , SPECIES_RELICANTH       , SPECIES_LUVDISC          }, // Water2
    { SPECIES_LUVDISC         , SPECIES_CHINCHOU        , SPECIES_LUVDISC          }, // Water2

    // --- #190 HORSEA (Water1/Dragon) as Mother ---
    { SPECIES_HORSEA          , SPECIES_TREECKO         , SPECIES_SOBBLE           }, // Dragon
    { SPECIES_HORSEA          , SPECIES_MUDKIP          , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_LOTAD           , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_WINGULL         , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_SURSKIT         , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_MAGIKARP        , SPECIES_HORSEA           }, // Dragon
    { SPECIES_HORSEA          , SPECIES_MARILL          , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_TRAPINCH        , SPECIES_HORSEA           }, // Dragon
    { SPECIES_HORSEA          , SPECIES_SWABLU          , SPECIES_DRAGALGE           }, // Dragon
    { SPECIES_HORSEA          , SPECIES_SEVIPER         , SPECIES_DREEPY           }, // Dragon
    { SPECIES_HORSEA          , SPECIES_CORPHISH        , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_FEEBAS          , SPECIES_HORSEA           }, // Water1/Dragon
    { SPECIES_HORSEA          , SPECIES_PSYDUCK         , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_SPHEAL          , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_CLAMPERL        , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_RELICANTH       , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_CORSOLA         , SPECIES_HORSEA           }, // Water1
    { SPECIES_HORSEA          , SPECIES_BAGON           , SPECIES_HORSEA           }, // Dragon

    // --- #193 BAGON (Dragon) as Mother ---
    { SPECIES_BAGON           , SPECIES_TREECKO         , SPECIES_BAGON            }, // Dragon

// Total entries: 1417
    { SPECIES_BAGON           , SPECIES_MAGIKARP        , SPECIES_BAGON            }, // Dragon
    { SPECIES_BAGON           , SPECIES_TRAPINCH        , SPECIES_GIBLE            }, // Dragon
    { SPECIES_BAGON           , SPECIES_SWABLU          , SPECIES_DRUDDIGON            }, // Dragon
    { SPECIES_BAGON           , SPECIES_SEVIPER         , SPECIES_BAGON            }, // Dragon
    { SPECIES_BAGON           , SPECIES_FEEBAS          , SPECIES_JANGMO_O            }, // Dragon
    { SPECIES_BAGON           , SPECIES_HORSEA          , SPECIES_FRIGIBAX            }, // Dragon

    // === Genderless Species Pairs (order doesn't matter) ===
    { SPECIES_MAGNEMITE       , SPECIES_VOLTORB         , SPECIES_MAGNEMITE        }, // Mineral
    { SPECIES_MAGNEMITE       , SPECIES_LUNATONE        , SPECIES_MAGNEMITE        }, // Mineral
    { SPECIES_MAGNEMITE       , SPECIES_SOLROCK         , SPECIES_MAGNEMITE        }, // Mineral
    { SPECIES_MAGNEMITE       , SPECIES_BALTOY          , SPECIES_MAGNEMITE        }, // Mineral
    { SPECIES_MAGNEMITE       , SPECIES_BELDUM          , SPECIES_MAGNEMITE        }, // Mineral
    { SPECIES_VOLTORB         , SPECIES_LUNATONE        , SPECIES_VOLTORB          }, // Mineral
    { SPECIES_VOLTORB         , SPECIES_SOLROCK         , SPECIES_VOLTORB          }, // Mineral
    { SPECIES_VOLTORB         , SPECIES_BALTOY          , SPECIES_VOLTORB          }, // Mineral
    { SPECIES_VOLTORB         , SPECIES_BELDUM          , SPECIES_VOLTORB          }, // Mineral
    { SPECIES_LUNATONE        , SPECIES_SOLROCK         , SPECIES_MINIOR         }, // Mineral
    { SPECIES_LUNATONE        , SPECIES_BALTOY          , SPECIES_LUNATONE         }, // Mineral
    { SPECIES_LUNATONE        , SPECIES_BELDUM          , SPECIES_GLIMMET         }, // Mineral
    { SPECIES_SOLROCK         , SPECIES_BALTOY          , SPECIES_STARYU          }, // Mineral
    { SPECIES_SOLROCK         , SPECIES_BELDUM          , SPECIES_SOLROCK          }, // Mineral
    { SPECIES_BALTOY          , SPECIES_BELDUM          , SPECIES_BALTOY           }, // Mineral
};

static u16 TryApplyBreedingMutation(u16 species, struct DayCare *daycare, u8 *parentSlots)
{
    u32 i;
    u16 motherSpecies, fatherSpecies;
    u16 motherBaseSpecies, fatherBaseSpecies;

    // If mutative incense is installed in the pen's diffuser, guarantee the mutation attempt.
    // Otherwise, 1 in P_BREEDING_MUTATION_CHANCE chance to attempt a mutation.
    if (daycare->incenseItem != ITEM_MUTATIVE_INCENSE
        && (Random() % P_BREEDING_MUTATION_CHANCE) != 0)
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

    // Genderless + Ditto exception:
    // When a genderless mon breeds with Ditto, use the Pokemon Assistant
    // (3rd mon slot) as a substitute second parent for mutation table lookups.
    if (gRanchActiveSlot < RANCH_THIRD_SLOT_COUNT)
    {
        bool8 motherIsDitto = IS_DITTO(motherBaseSpecies);
        bool8 fatherIsDitto = IS_DITTO(fatherBaseSpecies);
        u16 genderlessMon = SPECIES_NONE;

        if (motherIsDitto && GetBoxMonGender(&daycare->mons[parentSlots[1]].mon) == MON_GENDERLESS)
            genderlessMon = fatherBaseSpecies;
        else if (fatherIsDitto && GetBoxMonGender(&daycare->mons[parentSlots[0]].mon) == MON_GENDERLESS)
            genderlessMon = motherBaseSpecies;

        if (genderlessMon != SPECIES_NONE)
        {
            struct BoxPokemon *assistant = &gSaveBlock1Ptr->ranchThirdMon[gRanchActiveSlot];
            u16 assistantSpecies = GetBoxMonData(assistant, MON_DATA_SPECIES);

            if (assistantSpecies != SPECIES_NONE && GetBoxMonGender(assistant) == MON_GENDERLESS)
            {
                u16 assistantBase = GetEggSpecies(assistantSpecies);

                // Try both orderings since the table isn't symmetric
                for (i = 0; i < ARRAY_COUNT(sBreedingMutationTable); i++)
                {
                    if ((sBreedingMutationTable[i].motherBaseSpecies == genderlessMon
                      && sBreedingMutationTable[i].fatherBaseSpecies == assistantBase)
                     || (sBreedingMutationTable[i].motherBaseSpecies == assistantBase
                      && sBreedingMutationTable[i].fatherBaseSpecies == genderlessMon))
                    {
                        return sBreedingMutationTable[i].mutatedSpecies;
                    }
                }
            }
        }
    }

    // No match found in table, keep original species
    return species;
}
#endif // P_BREEDING_MUTATIONS

const struct BreedingMutationEntry *GetBreedingMutationTable(u32 *count)
{
#if P_BREEDING_MUTATIONS == TRUE
    *count = ARRAY_COUNT(sBreedingMutationTable);
    return sBreedingMutationTable;
#else
    *count = 0;
    return NULL;
#endif
}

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

    // Regional Incense: override offspring to the regional form matching the incense's region.
    {
        u32 incenseRegion = REGION_NONE;
        switch (daycare->incenseItem)
        {
        case ITEM_TROPICAL_INCENSE: incenseRegion = REGION_ALOLA;  break;
        case ITEM_REGAL_INCENSE:    incenseRegion = REGION_GALAR;  break;
        case ITEM_ANCIENT_INCENSE:  incenseRegion = REGION_HISUI;  break;
        case ITEM_EXOTIC_INCENSE:   incenseRegion = REGION_PALDEA; break;
        }
        if (incenseRegion != REGION_NONE)
            species = GetRegionalFormByRegion(species, incenseRegion);
    }

    SetInitialEggData(&egg, species, daycare);
    InheritIVs(&egg, daycare);
#if P_BREEDING_STAT_INHERITANCE
    ApplyBreedingStatInheritance(&egg, daycare);
#endif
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
    FlagClear(FLAG_PENDING_RANCH_EGG_START + gRanchActiveSlot);
}

// Process egg production and hatching for a given number of elapsed fakeRTC minutes.
// Returns TRUE if an egg in the party is ready to hatch.
static bool8 TryProduceOrHatchEggTimed(struct DayCare *daycare, u32 elapsedMinutes)
{
    u32 i, validEggs = 0;
    u32 timeRatio = FakeRtc_GetSecondsRatio();
    u32 stepsToAdd = elapsedMinutes * timeRatio;

    for (i = 0; i < DAYCARE_MON_COUNT; i++)
    {
        if (GetBoxMonData(&daycare->mons[i].mon, MON_DATA_SANITY_HAS_SPECIES))
        {
            if (daycare->training)
                daycare->mons[i].steps += stepsToAdd;
            validEggs++;
        }
    }

    // Accumulate minutes toward egg cycle
    daycare->minuteAccumulator += elapsedMinutes;

    // Process full egg cycles
    while (daycare->minuteAccumulator >= EGG_CYCLE_MINUTES)
    {
        daycare->minuteAccumulator -= EGG_CYCLE_MINUTES;

        // Check if an egg should be produced
        if (daycare->offspringPersonality == 0 && validEggs == DAYCARE_MON_COUNT)
        {
            u8 compatibility = ModifyBreedingScoreForOvalCharm(GetDaycareCompatibilityScore(daycare));
            if (compatibility > (Random() * 100u) / USHRT_MAX)
                TriggerPendingDaycareEgg();
        }

        // Try to hatch Egg in party
        {
            u32 eggCycles;
            u8 toSub = GetEggCyclesToSubtract();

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
    }

    return FALSE;
}

bool8 ShouldEggHatch(void)
{
    u8 savedSlot = gRanchActiveSlot;

    for (u8 s = 0; s < RANCH_SLOT_COUNT; s++)
    {
        struct DayCare *daycare = &gSaveBlock1Ptr->ranchSlots[s];
        u32 currentMinute = GetFakeRtcTotalMinutes();
        u32 elapsed = 0;

        // Detect uninitialized or corrupted lastEggCheckMinute.
        // This handles: new saves (0), legacy saves (struct layout shift),
        // and any case where the stored value is wildly inconsistent.
        if (daycare->lastEggCheckMinute == 0
         || currentMinute < daycare->lastEggCheckMinute
         || (currentMinute - daycare->lastEggCheckMinute) > 1440)
        {
            daycare->lastEggCheckMinute = currentMinute;
            daycare->minuteAccumulator = 0; // Clear stale accumulator data
            continue;
        }

        // Calculate elapsed minutes since last check
        elapsed = currentMinute - daycare->lastEggCheckMinute;
        daycare->lastEggCheckMinute = currentMinute;

        if (elapsed == 0)
            continue;

        gRanchActiveSlot = s;
        if (TryProduceOrHatchEggTimed(daycare, elapsed))
        {
            gRanchActiveSlot = savedSlot;
            return TRUE;
        }
    }
    gRanchActiveSlot = savedSlot;
    return FALSE;
}

// Called when sleeping to bulk-apply elapsed fakeRTC minutes toward egg production.
// This should be called AFTER the fakeRTC has been advanced by the sleep.
void Daycare_ApplyElapsedTime(u32 elapsedMinutes)
{
    u8 savedSlot = gRanchActiveSlot;

    for (u8 s = 0; s < RANCH_SLOT_COUNT; s++)
    {
        struct DayCare *daycare = &gSaveBlock1Ptr->ranchSlots[s];
        gRanchActiveSlot = s;

        TryProduceOrHatchEggTimed(daycare, elapsedMinutes);

        // Sync the last check time so ShouldEggHatch doesn't double-count
        daycare->lastEggCheckMinute = GetFakeRtcTotalMinutes();
    }
    gRanchActiveSlot = savedSlot;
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

// Returns 1 if the active pen has an incense diffuser purchased, 0 otherwise.
void RanchHasDiffuser(void)
{
    u16 diffusersPurchased = VarGet(VAR_RANCH_DIFFUSERS_PURCHASED);
    gSpecialVar_Result = (gRanchActiveSlot < diffusersPurchased) ? 1 : 0;
}

// Returns the installed incense item ID into VAR_RESULT (0 = none).
// Buffers the incense name into STR_VAR_1 if one is installed.
void RanchGetInstalledIncense(void)
{
    u16 item = gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].incenseItem;
    gSpecialVar_Result = item;
    if (item != ITEM_NONE)
        CopyItemName(item, gStringVar1);
}

// Installs incense from VAR_0x8004 into the active pen.
// Checks the player's bag for the item and removes it on install.
// If the pen already had an incense, the old one is returned to the bag.
// VAR_RESULT = 1 on success, 0 on failure (no diffuser or item not in bag).
void RanchInstallIncense(void)
{
    u16 diffusersPurchased = VarGet(VAR_RANCH_DIFFUSERS_PURCHASED);
    u16 newItem = gSpecialVar_0x8004;
    u16 oldItem;

    if (gRanchActiveSlot >= diffusersPurchased)
    {
        gSpecialVar_Result = 0;
        return;
    }

    if (!CheckBagHasItem(newItem, 1))
    {
        gSpecialVar_Result = 0;
        return;
    }

    // Return old incense to bag if one was installed
    oldItem = gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].incenseItem;
    if (oldItem != ITEM_NONE)
        AddBagItem(oldItem, 1);

    RemoveBagItem(newItem, 1);
    gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].incenseItem = newItem;
    CopyItemName(newItem, gStringVar1);
    gSpecialVar_Result = 1;
}

// Removes the installed incense from the active pen and returns it to the bag.
// VAR_RESULT = the item that was removed (0 if nothing was installed).
void RanchRemoveIncense(void)
{
    u16 item = gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].incenseItem;
    gSaveBlock1Ptr->ranchSlots[gRanchActiveSlot].incenseItem = ITEM_NONE;
    if (item != ITEM_NONE)
    {
        AddBagItem(item, 1);
        CopyItemName(item, gStringVar1);
    }
    gSpecialVar_Result = item;
}

// =====================================================
// Pokemon Assistant (3rd mon slot) – pens 0-1 only
// =====================================================

// Checks whether the active pen supports an assistant slot and whether one is present.
// VAR_RESULT: 0 = slot not available for this pen, 1 = slot empty, 2 = slot occupied
// If occupied, buffers the assistant's nickname into STR_VAR_1.
void RanchGetAssistantInfo(void)
{
    u16 extraMons = VarGet(VAR_RANCH_EXTRA_MONS);

    if (gRanchActiveSlot >= RANCH_THIRD_SLOT_COUNT || gRanchActiveSlot >= extraMons)
    {
        gSpecialVar_Result = 0; // not available
        return;
    }

    struct BoxPokemon *assistant = &gSaveBlock1Ptr->ranchThirdMon[gRanchActiveSlot];
    u16 species = GetBoxMonData(assistant, MON_DATA_SPECIES);

    if (species == SPECIES_NONE)
    {
        gSpecialVar_Result = 1; // empty
    }
    else
    {
        GetBoxMonNickname(assistant, gStringVar1);
        gSpecialVar_Result = 2; // occupied
    }
}

// Stores the selected party mon into the active pen's assistant slot.
// The mon is removed from the party.
// Expects the party selection to have been made via ChooseSendDaycareMon.
void RanchStoreAssistant(void)
{
    u8 monId;

    if (gRanchActiveSlot >= RANCH_THIRD_SLOT_COUNT)
        return;

    monId = GetCursorSelectionMonId();
    gSaveBlock1Ptr->ranchThirdMon[gRanchActiveSlot] = gPlayerParty[monId].box;
    GetBoxMonNickname(&gSaveBlock1Ptr->ranchThirdMon[gRanchActiveSlot], gStringVar1);
    ZeroMonData(&gPlayerParty[monId]);
    CompactPartySlots();
    CalculatePlayerPartyCount();
}

// Returns the assistant mon to the player's party.
// VAR_RESULT = species (for cry). Buffers nickname into STR_VAR_1.
void RanchRemoveAssistant(void)
{
    struct BoxPokemon *assistant;
    struct Pokemon mon;
    u16 species;

    if (gRanchActiveSlot >= RANCH_THIRD_SLOT_COUNT)
    {
        gSpecialVar_Result = SPECIES_NONE;
        return;
    }

    assistant = &gSaveBlock1Ptr->ranchThirdMon[gRanchActiveSlot];
    species = GetBoxMonData(assistant, MON_DATA_SPECIES);

    if (species == SPECIES_NONE)
    {
        gSpecialVar_Result = SPECIES_NONE;
        return;
    }

    // Rebuild a full Pokemon from the BoxPokemon
    ZeroMonData(&mon);
    mon.box = *assistant;
    CalculateMonStats(&mon);
    GetBoxMonNickname(assistant, gStringVar1);

    // Add to party
    gPlayerParty[CalculatePlayerPartyCount()] = mon;
    CalculatePlayerPartyCount();

    // Clear the assistant slot
    ZeroBoxMonData(assistant);
    gSpecialVar_Result = species;
}
