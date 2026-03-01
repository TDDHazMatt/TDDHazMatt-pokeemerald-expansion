#include "global.h"
#include "ranch_jobs.h"
#include "random.h"
#include "string_util.h"
#include "pokemon.h"
#include "pokemon_storage_system.h"
#include "party_menu.h"
#include "event_data.h"
#include "money.h"
#include "rtc.h"
#include "move.h"
#include "constants/species.h"
#include "constants/moves.h"
#include "constants/characters.h"

// ──────────────────────────────────────────────
// Species pools & per-species move requirements
// (Routes 101-103, moves are real level-up moves)
// ──────────────────────────────────────────────

struct SpeciesWithMoves {
    u16 species;
    u16 moves[4]; // learnable level-up moves (MOVE_NONE padded)
};

// Easy pool: common species, no move reqs used
static const u16 sEasySpecies[] = {
    SPECIES_ZIGZAGOON,
    SPECIES_POOCHYENA,
    SPECIES_WURMPLE,
    SPECIES_MAGIKARP,
};

// Medium pool: species + valid early moves
static const struct SpeciesWithMoves sMediumSpecies[] = {
    { SPECIES_LOTAD,   { MOVE_ABSORB,     MOVE_BUBBLE,     MOVE_GROWL,      MOVE_NONE } },
    { SPECIES_SEEDOT,  { MOVE_HARDEN,     MOVE_GROWTH,     MOVE_BIDE,       MOVE_NONE } },
    { SPECIES_WINGULL, { MOVE_WATER_GUN,  MOVE_GROWL,      MOVE_SUPERSONIC, MOVE_NONE } },
    { SPECIES_MARILL,  { MOVE_WATER_GUN,  MOVE_ROLLOUT,    MOVE_TAIL_WHIP,  MOVE_NONE } },
    { SPECIES_GOLDEEN, { MOVE_PECK,       MOVE_TAIL_WHIP,  MOVE_SUPERSONIC, MOVE_NONE } },
};

// Hard pool: rarer species + valid moves
static const struct SpeciesWithMoves sHardSpecies[] = {
    { SPECIES_RALTS,    { MOVE_CONFUSION,  MOVE_DOUBLE_TEAM, MOVE_GROWL,     MOVE_NONE } },
    { SPECIES_CORPHISH, { MOVE_BUBBLE,     MOVE_HARDEN,      MOVE_VICE_GRIP, MOVE_LEER } },
};

#define EASY_SPECIES_COUNT   ARRAY_COUNT(sEasySpecies)
#define MEDIUM_SPECIES_COUNT ARRAY_COUNT(sMediumSpecies)
#define HARD_SPECIES_COUNT   ARRAY_COUNT(sHardSpecies)

// ──────────────────────────────────────────────
// Internal helpers
// ──────────────────────────────────────────────

static struct RanchJobBoard *GetJobBoard(void)
{
    return &gSaveBlock1Ptr->ranchJobBoard;
}

// Pick a random valid move from a SpeciesWithMoves entry
static u16 PickRandomMove(const struct SpeciesWithMoves *entry)
{
    u8 count = 0;
    u8 i;
    for (i = 0; i < 4; i++)
    {
        if (entry->moves[i] != MOVE_NONE)
            count++;
        else
            break;
    }
    if (count == 0)
        return MOVE_NONE;
    return entry->moves[Random() % count];
}

static void GenerateRequest(struct RanchRequest *req, u8 difficulty)
{
    req->difficulty = difficulty;
    req->fulfilled = 0;
    req->declined = FALSE;
    req->gender = MON_GENDERLESS; // any
    req->minLevel = 0;
    req->moveRequired = MOVE_NONE;

    switch (difficulty)
    {
    case 1: // Easy — common species, qty 1, no requirements
    default:
        req->species = sEasySpecies[Random() % EASY_SPECIES_COUNT];
        req->quantity = 1;
        req->reward = 500 + (Random() % 6) * 100; // ¥500-1000
        break;

    case 2: // Medium — less common, qty 1-2, gender OR level 5-10
    {
        u32 idx = Random() % MEDIUM_SPECIES_COUNT;
        req->species = sMediumSpecies[idx].species;
        req->quantity = 1 + (Random() % 2); // 1-2
        req->reward = 1000 + (Random() % 11) * 100; // ¥1000-2000

        // 50% chance gender requirement
        if (Random() % 2)
            req->gender = (Random() % 2) ? MON_MALE : MON_FEMALE;
        // 50% chance level requirement (5-10)
        if (Random() % 2)
            req->minLevel = 5 + (Random() % 6);
        break;
    }

    case 3: // Hard — rare, qty 1-2, gender + level 10-15 + maybe move
    {
        u32 idx = Random() % HARD_SPECIES_COUNT;
        req->species = sHardSpecies[idx].species;
        req->quantity = 1 + (Random() % 2); // 1-2
        req->reward = 2000 + (Random() % 21) * 100; // ¥2000-4000

        // Gender requirement
        req->gender = (Random() % 2) ? MON_MALE : MON_FEMALE;
        // Level requirement (10-15)
        req->minLevel = 10 + (Random() % 6);

        // 50% chance move requirement (species-specific)
        if (Random() % 2)
            req->moveRequired = PickRandomMove(&sHardSpecies[idx]);
        break;
    }
    }
}

static void RefreshEmptySlots(void)
{
    struct RanchJobBoard *board = GetJobBoard();
    u32 i;
    u16 today;

    RtcCalcLocalTime();
    today = gLocalTime.days;

    // Only refresh once per day
    if (board->lastRefreshDay >= today && board->lastRefreshDay != 0)
        return;

    board->lastRefreshDay = today;

    for (i = 0; i < RANCH_REQUEST_COUNT; i++)
    {
        struct RanchRequest *req = &board->requests[i];
        if (req->species == SPECIES_NONE || req->declined)
        {
            // Slots 0-1 easy, 2 medium, 3 hard
            u8 diff;
            if (i <= 1)
                diff = 1;
            else if (i == 2)
                diff = 2;
            else
                diff = 3;

            GenerateRequest(req, diff);
        }
    }
}

// ──────────────────────────────────────────────
// Specials (called from scripts)
// ──────────────────────────────────────────────

// Refreshes empty/declined slots if a new day has passed.
void RanchJobBoard_Refresh(void)
{
    struct RanchJobBoard *board = GetJobBoard();
    u32 i;
    bool8 allEmpty = TRUE;

    for (i = 0; i < RANCH_REQUEST_COUNT; i++)
    {
        if (board->requests[i].species != SPECIES_NONE && !board->requests[i].declined)
        {
            allEmpty = FALSE;
            break;
        }
    }

    if (allEmpty)
        board->lastRefreshDay = 0; // force refresh

    RefreshEmptySlots();
}

// VAR_0x8004 = slot index (0-3)
// VAR_RESULT: 0=empty, 1=active, 2=complete, 3=declined
void RanchJobBoard_GetSlotState(void)
{
    struct RanchRequest *req = &GetJobBoard()->requests[gSpecialVar_0x8004];

    if (req->species == SPECIES_NONE)
        gSpecialVar_Result = 0;
    else if (req->declined)
        gSpecialVar_Result = 3;
    else if (req->fulfilled >= req->quantity)
        gSpecialVar_Result = 2;
    else
        gSpecialVar_Result = 1;
}

// VAR_0x8004 = slot index
// STR_VAR_1 = species name
// STR_VAR_2 = "fulfilled/quantity"
// STR_VAR_3 = requirements summary
void RanchJobBoard_BufferRequestInfo(void)
{
    struct RanchRequest *req = &GetJobBoard()->requests[gSpecialVar_0x8004];
    u8 *p;

    // STR_VAR_1 = species name
    StringCopy(gStringVar1, GetSpeciesName(req->species));

    // STR_VAR_2 = "X/Y"
    ConvertIntToDecimalStringN(gStringVar2, req->fulfilled, STR_CONV_MODE_LEFT_ALIGN, 1);
    p = gStringVar2 + StringLength(gStringVar2);
    *p++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(p, req->quantity, STR_CONV_MODE_LEFT_ALIGN, 1);

    // STR_VAR_3 = requirements text
    p = gStringVar3;

    if (req->gender == MON_MALE)
    {
        *p++ = CHAR_MALE;
        *p++ = CHAR_SPACE;
    }
    else if (req->gender == MON_FEMALE)
    {
        *p++ = CHAR_FEMALE;
        *p++ = CHAR_SPACE;
    }

    if (req->minLevel > 0)
    {
        *p++ = CHAR_L;
        *p++ = CHAR_v;
        *p++ = CHAR_PERIOD;
        p = ConvertIntToDecimalStringN(p, req->minLevel, STR_CONV_MODE_LEFT_ALIGN, 2);
        *p++ = CHAR_PLUS;
        *p++ = CHAR_SPACE;
    }

    if (req->moveRequired != MOVE_NONE)
    {
        p = StringCopy(p, GetMoveName(req->moveRequired));
        *p++ = CHAR_SPACE;
    }

    // Append reward
    *p++ = CHAR_CURRENCY;
    p = ConvertIntToDecimalStringN(p, req->reward, STR_CONV_MODE_LEFT_ALIGN, 5);
    *p = EOS;
}

// VAR_0x8004 = slot index
// Decline request. Partial payout in VAR_RESULT.
void RanchJobBoard_DeclineRequest(void)
{
    struct RanchRequest *req = &GetJobBoard()->requests[gSpecialVar_0x8004];
    u32 payout = 0;

    if (req->fulfilled > 0)
    {
        // (reward * 0.8) * fulfilled / quantity
        payout = ((u32)req->reward * 4 / 5) * req->fulfilled / req->quantity;
    }

    req->declined = TRUE;
    gSpecialVar_Result = payout;

    if (payout > 0)
        AddMoney(&gSaveBlock1Ptr->money, payout);
}

// VAR_0x8004 = request slot, VAR_0x8005 = party slot
// VAR_RESULT: 0=doesn't match, 1=matches
void RanchJobBoard_CheckPartyMon(void)
{
    struct RanchRequest *req = &GetJobBoard()->requests[gSpecialVar_0x8004];
    struct Pokemon *mon = &gPlayerParty[gSpecialVar_0x8005];
    u32 j;

    gSpecialVar_Result = 0;

    if (GetMonData(mon, MON_DATA_SPECIES) != req->species)
        return;
    if (GetMonData(mon, MON_DATA_IS_EGG))
        return;
    if (req->gender == MON_MALE && GetMonGender(mon) != MON_MALE)
        return;
    if (req->gender == MON_FEMALE && GetMonGender(mon) != MON_FEMALE)
        return;
    if (req->minLevel > 0 && GetMonData(mon, MON_DATA_LEVEL) < req->minLevel)
        return;

    if (req->moveRequired != MOVE_NONE)
    {
        bool8 hasMove = FALSE;
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            if (GetMonData(mon, MON_DATA_MOVE1 + j) == req->moveRequired)
            {
                hasMove = TRUE;
                break;
            }
        }
        if (!hasMove)
            return;
    }

    gSpecialVar_Result = 1;
}

// VAR_0x8004 = request slot, VAR_0x8005 = party slot
// Takes the mon and increments fulfilled.
// VAR_RESULT: 1=complete, 0=still in progress
void RanchJobBoard_DeliverMon(void)
{
    struct RanchRequest *req = &GetJobBoard()->requests[gSpecialVar_0x8004];

    ZeroMonData(&gPlayerParty[gSpecialVar_0x8005]);
    CompactPartySlots();
    CalculatePlayerPartyCount();

    req->fulfilled++;
    gSpecialVar_Result = (req->fulfilled >= req->quantity) ? 1 : 0;
}

// VAR_0x8004 = slot index
// Pays reward, clears slot. VAR_RESULT = reward amount.
void RanchJobBoard_CollectReward(void)
{
    struct RanchRequest *req = &GetJobBoard()->requests[gSpecialVar_0x8004];

    AddMoney(&gSaveBlock1Ptr->money, req->reward);
    gSpecialVar_Result = req->reward;

    // Clear the slot — will show as empty until next day refresh
    req->species = SPECIES_NONE;
    req->quantity = 0;
    req->fulfilled = 0;
    req->declined = FALSE;
    req->reward = 0;
}
