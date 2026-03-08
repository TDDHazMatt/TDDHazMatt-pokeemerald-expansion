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
#include "pokedex.h"
#include "daycare.h"
#include "constants/species.h"
#include "constants/moves.h"
#include "constants/characters.h"
#include "constants/pokedex.h"

// ──────────────────────────────────────────────
// Fallback pools (route 101-103 species)
// Used when player has seen fewer than 7 species
// ──────────────────────────────────────────────

static const u16 sFallbackSpecies[] = {
    SPECIES_ZIGZAGOON,
    SPECIES_POOCHYENA,
    SPECIES_WURMPLE,
    SPECIES_MAGIKARP,
    SPECIES_LOTAD,
    SPECIES_SEEDOT,
    SPECIES_WINGULL,
    SPECIES_MARILL,
    SPECIES_GOLDEEN,
    SPECIES_RALTS,
    SPECIES_CORPHISH,
};

#define FALLBACK_SPECIES_COUNT ARRAY_COUNT(sFallbackSpecies)
#define MIN_SEEN_FOR_DYNAMIC 7
#define MAX_POOL_SIZE 1024

// ──────────────────────────────────────────────
// Dynamic pool building
// ──────────────────────────────────────────────

// Build the pool of all seen species. Returns count.
static u32 BuildSeenSpeciesPool(u16 *buf, u32 maxCount)
{
    u32 count = 0;
    u32 i;

    for (i = 1; i <= NATIONAL_DEX_COUNT && count < maxCount; i++)
    {
        if (GetSetPokedexFlag(i, FLAG_GET_SEEN))
        {
            u16 species = NationalPokedexNumToSpecies(i);
            if (species != SPECIES_NONE)
            {
                buf[count++] = species;
            }
        }
    }
    return count;
}

// Check if a species is already in a buffer
static bool8 SpeciesInPool(const u16 *pool, u32 poolCount, u16 species)
{
    u32 i;
    for (i = 0; i < poolCount; i++)
    {
        if (pool[i] == species)
            return TRUE;
    }
    return FALSE;
}

// Build the pool of mutation-only species (species obtainable via mutation
// of seen pokemon, but filtered to only include genuinely new species).
// Returns count of mutation-only species added.
static u32 BuildMutationPool(u16 *buf, u32 maxCount, const u16 *seenPool, u32 seenCount)
{
    u32 mutCount = 0;
    u32 tableSize;
    const struct BreedingMutationEntry *table = GetBreedingMutationTable(&tableSize);
    u32 i;

    if (table == NULL || tableSize == 0)
        return 0;

    // Build a shuffled index array (Fisher-Yates) to avoid bias
    // Use a stack-local index array — tableSize can be large, but
    // we'll iterate and only use random selection from the table.
    // Since we can't stack-allocate tableSize entries (could be >1000),
    // we use a randomized start offset and stride approach instead.
    {
        u32 startOffset = Random() % tableSize;
        u32 stride = 1;

        // Pick a coprime stride for pseudo-random iteration order
        // Any odd stride is coprime with even tableSize (or close to it)
        if (tableSize > 1)
            stride = 1 + 2 * (Random() % (tableSize / 2));
        if (stride == 0)
            stride = 1;

        for (i = 0; i < tableSize && mutCount < maxCount; i++)
        {
            u32 idx = (startOffset + i * stride) % tableSize;
            const struct BreedingMutationEntry *entry = &table[idx];

            // Skip if the mutated species IS the mother (not a real mutation)
            if (entry->mutatedSpecies == entry->motherBaseSpecies)
                continue;

            // Both parents must be seen
            if (!GetSetPokedexFlag(SpeciesToNationalPokedexNum(entry->motherBaseSpecies), FLAG_GET_SEEN))
                continue;
            if (!GetSetPokedexFlag(SpeciesToNationalPokedexNum(entry->fatherBaseSpecies), FLAG_GET_SEEN))
                continue;

            // Skip if already in the seen pool or already added to mutation pool
            if (SpeciesInPool(seenPool, seenCount, entry->mutatedSpecies))
                continue;
            if (SpeciesInPool(buf, mutCount, entry->mutatedSpecies))
                continue;

            buf[mutCount++] = entry->mutatedSpecies;
        }
    }

    return mutCount;
}

// ──────────────────────────────────────────────
// Internal helpers
// ──────────────────────────────────────────────

static struct RanchJobBoard *GetJobBoard(void)
{
    return &gSaveBlock1Ptr->ranchJobBoard;
}

// Pool buffers in EWRAM (IWRAM is at capacity)
static EWRAM_DATA u16 sSeenPool[MAX_POOL_SIZE] = {0};
static EWRAM_DATA u16 sMutationPool[MAX_POOL_SIZE] = {0};

// Pick a random level-up move from a species' learnset
static u16 PickRandomLevelUpMove(u16 species)
{
    u16 moves[64]; // Generous buffer for level-up moves
    u8 count;
    u32 i;

    count = GetLevelUpMovesBySpecies(species, moves);
    if (count == 0)
        return MOVE_NONE;

    // Filter out MOVE_NONE entries and count valid moves
    {
        u8 validCount = 0;
        for (i = 0; i < count; i++)
        {
            if (moves[i] != MOVE_NONE)
                validCount++;
        }
        if (validCount == 0)
            return MOVE_NONE;

        // Pick a random valid move
        {
            u8 pick = Random() % validCount;
            u8 seen = 0;
            for (i = 0; i < count; i++)
            {
                if (moves[i] != MOVE_NONE)
                {
                    if (seen == pick)
                        return moves[i];
                    seen++;
                }
            }
        }
    }
    return MOVE_NONE;
}

static void GenerateRequest(struct RanchRequest *req, u8 difficulty)
{
    u32 seenCount, mutCount;

    req->difficulty = difficulty;
    req->fulfilled = 0;
    req->declined = FALSE;
    req->gender = MON_GENDERLESS; // any
    req->minLevel = 0;
    req->moveRequired = MOVE_NONE;

    // Build dynamic pools
    seenCount = BuildSeenSpeciesPool(sSeenPool, MAX_POOL_SIZE);
    mutCount = BuildMutationPool(sMutationPool, MAX_POOL_SIZE, sSeenPool, seenCount);

    // Fallback: if player has seen fewer than MIN_SEEN_FOR_DYNAMIC species,
    // use the hardcoded route 101-103 fallback pool for all slots
    if (seenCount < MIN_SEEN_FOR_DYNAMIC)
    {
        u32 idx = Random() % FALLBACK_SPECIES_COUNT;
        req->species = sFallbackSpecies[idx];

        switch (difficulty)
        {
        case 1: // Easy
        default:
            req->quantity = 1;
            req->reward = 500 + (Random() % 6) * 100; // ¥500-1000
            break;
        case 2: // Medium
            req->quantity = 1 + (Random() % 2); // 1-2
            req->reward = 1000 + (Random() % 11) * 100; // ¥1000-2000
            if (Random() % 2)
                req->gender = (Random() % 2) ? MON_MALE : MON_FEMALE;
            if (Random() % 2)
                req->minLevel = 5 + (Random() % 6);
            break;
        case 3: // Hard — still from fallback pool since not enough seen for mutations
            req->quantity = 1 + (Random() % 2);
            req->reward = 2000 + (Random() % 21) * 100; // ¥2000-4000
            req->gender = (Random() % 2) ? MON_MALE : MON_FEMALE;
            req->minLevel = 10 + (Random() % 6);
            if (Random() % 2)
                req->moveRequired = PickRandomLevelUpMove(req->species);
            break;
        }
        return;
    }

    // Dynamic pool mode
    switch (difficulty)
    {
    case 1: // Easy — open pool (seen + mutations), qty 1, no extra requirements
    default:
    {
        u32 totalPool = seenCount + mutCount;
        u32 idx = Random() % totalPool;
        req->species = (idx < seenCount) ? sSeenPool[idx] : sMutationPool[idx - seenCount];
        req->quantity = 1;
        req->reward = 500 + (Random() % 6) * 100; // ¥500-1000
        break;
    }

    case 2: // Medium — open pool, qty 1-2, gender OR level requirement
    {
        u32 totalPool = seenCount + mutCount;
        u32 idx = Random() % totalPool;
        req->species = (idx < seenCount) ? sSeenPool[idx] : sMutationPool[idx - seenCount];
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

    case 3: // Hard — mutation-only pool, gender + level + maybe move
    {
        if (mutCount > 0)
        {
            // Pick from mutation-only pool
            req->species = sMutationPool[Random() % mutCount];
        }
        else
        {
            // No mutations available, fall back to combined pool
            u32 totalPool = seenCount + mutCount;
            u32 idx = Random() % totalPool;
            req->species = (idx < seenCount) ? sSeenPool[idx] : sMutationPool[idx - seenCount];
        }
        req->quantity = 1 + (Random() % 2); // 1-2
        req->reward = 2000 + (Random() % 21) * 100; // ¥2000-4000

        // Gender requirement
        req->gender = (Random() % 2) ? MON_MALE : MON_FEMALE;
        // Level requirement (10-15)
        req->minLevel = 10 + (Random() % 6);

        // 50% chance move requirement (species-specific)
        if (Random() % 2)
            req->moveRequired = PickRandomLevelUpMove(req->species);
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
