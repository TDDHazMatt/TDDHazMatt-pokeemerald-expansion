#include "global.h"
#include "berry_jobs.h"
#include "random.h"
#include "string_util.h"
#include "item.h"
#include "event_data.h"
#include "money.h"
#include "rtc.h"
#include "constants/items.h"
#include "constants/characters.h"

// ──────────────────────────────────────────────
// Berry pools by difficulty tier
// ──────────────────────────────────────────────

// Easy: common status-cure & healing berries
static const u16 sEasyBerries[] = {
    ITEM_CHERI_BERRY,
    ITEM_CHESTO_BERRY,
    ITEM_PECHA_BERRY,
    ITEM_RAWST_BERRY,
    ITEM_ASPEAR_BERRY,
    ITEM_LEPPA_BERRY,
    ITEM_ORAN_BERRY,
    ITEM_PERSIM_BERRY,
};

// Medium: better healing & flavor berries
static const u16 sMediumBerries[] = {
    ITEM_SITRUS_BERRY,
    ITEM_LUM_BERRY,
    ITEM_FIGY_BERRY,
    ITEM_WIKI_BERRY,
    ITEM_MAGO_BERRY,
    ITEM_AGUAV_BERRY,
    ITEM_IAPAPA_BERRY,
    ITEM_RAZZ_BERRY,
    ITEM_BLUK_BERRY,
    ITEM_NANAB_BERRY,
    ITEM_WEPEAR_BERRY,
    ITEM_PINAP_BERRY,
};

// Hard: rare mutation / Berry Master berries
static const u16 sHardBerries[] = {
    ITEM_POMEG_BERRY,
    ITEM_KELPSY_BERRY,
    ITEM_QUALOT_BERRY,
    ITEM_HONDEW_BERRY,
    ITEM_GREPA_BERRY,
    ITEM_TAMATO_BERRY,
    ITEM_CORNN_BERRY,
    ITEM_MAGOST_BERRY,
    ITEM_RABUTA_BERRY,
    ITEM_NOMEL_BERRY,
    ITEM_SPELON_BERRY,
    ITEM_PAMTRE_BERRY,
    ITEM_WATMEL_BERRY,
    ITEM_DURIN_BERRY,
    ITEM_BELUE_BERRY,
};

#define EASY_BERRY_COUNT   ARRAY_COUNT(sEasyBerries)
#define MEDIUM_BERRY_COUNT ARRAY_COUNT(sMediumBerries)
#define HARD_BERRY_COUNT   ARRAY_COUNT(sHardBerries)

// ──────────────────────────────────────────────
// Internal helpers
// ──────────────────────────────────────────────

static struct BerryJobBoard *GetBerryBoard(void)
{
    return &gSaveBlock1Ptr->berryJobBoard;
}

static void GenerateBerryRequest(struct BerryRequest *req, u8 difficulty)
{
    req->difficulty = difficulty;
    req->fulfilled = 0;
    req->declined = FALSE;

    switch (difficulty)
    {
    case 1: // Easy — common berries, qty 3-6, ¥100-200 per berry
    default:
        req->berryItem = sEasyBerries[Random() % EASY_BERRY_COUNT];
        req->quantity = 3 + (Random() % 4);  // 3-6
        {
            u16 perBerry = 100 + (Random() % 11) * 10;  // ¥100-200
            req->reward = perBerry * req->quantity;
        }
        break;

    case 2: // Medium — flavor/healing berries, qty 2-4, ¥300-500 per berry
        req->berryItem = sMediumBerries[Random() % MEDIUM_BERRY_COUNT];
        req->quantity = 2 + (Random() % 3);  // 2-4
        {
            u16 perBerry = 300 + (Random() % 21) * 10;  // ¥300-500
            req->reward = perBerry * req->quantity;
        }
        break;

    case 3: // Hard — rare mutation berries, qty 1-3, ¥800-1500 per berry
        req->berryItem = sHardBerries[Random() % HARD_BERRY_COUNT];
        req->quantity = 1 + (Random() % 3);  // 1-3
        {
            u16 perBerry = 800 + (Random() % 8) * 100;  // ¥800-1500
            req->reward = perBerry * req->quantity;
        }
        break;
    }
}

static void RefreshEmptyBerrySlots(void)
{
    struct BerryJobBoard *board = GetBerryBoard();
    u32 i;
    u16 today;

    RtcCalcLocalTime();
    today = gLocalTime.days;

    // Only refresh once per day
    if (board->lastRefreshDay >= today && board->lastRefreshDay != 0)
        return;

    board->lastRefreshDay = today;

    for (i = 0; i < BERRY_REQUEST_COUNT; i++)
    {
        struct BerryRequest *req = &board->requests[i];
        if (req->berryItem == ITEM_NONE || req->declined)
        {
            // Slots 0-1 easy, 2 medium, 3 hard
            u8 diff;
            if (i <= 1)
                diff = 1;
            else if (i == 2)
                diff = 2;
            else
                diff = 3;

            GenerateBerryRequest(req, diff);
        }
    }
}

// ──────────────────────────────────────────────
// Specials (called from scripts)
// ──────────────────────────────────────────────

// Refreshes empty/declined slots if a new day has passed.
void BerryJobBoard_Refresh(void)
{
    struct BerryJobBoard *board = GetBerryBoard();
    u32 i;
    bool8 allEmpty = TRUE;

    for (i = 0; i < BERRY_REQUEST_COUNT; i++)
    {
        if (board->requests[i].berryItem != ITEM_NONE && !board->requests[i].declined)
        {
            allEmpty = FALSE;
            break;
        }
    }

    if (allEmpty)
        board->lastRefreshDay = 0; // force refresh

    RefreshEmptyBerrySlots();
}

// VAR_0x8004 = slot index (0-3)
// VAR_RESULT: 0=empty, 1=active, 2=complete, 3=declined
void BerryJobBoard_GetSlotState(void)
{
    struct BerryRequest *req = &GetBerryBoard()->requests[gSpecialVar_0x8004];

    if (req->berryItem == ITEM_NONE)
        gSpecialVar_Result = 0;
    else if (req->declined)
        gSpecialVar_Result = 3;
    else if (req->fulfilled >= req->quantity)
        gSpecialVar_Result = 2;
    else
        gSpecialVar_Result = 1;
}

// VAR_0x8004 = slot index
// STR_VAR_1 = berry name
// STR_VAR_2 = "fulfilled/quantity"
// STR_VAR_3 = reward amount
void BerryJobBoard_BufferRequestInfo(void)
{
    struct BerryRequest *req = &GetBerryBoard()->requests[gSpecialVar_0x8004];
    u8 *p;

    // STR_VAR_1 = berry item name
    CopyItemName(req->berryItem, gStringVar1);

    // STR_VAR_2 = "X/Y"
    ConvertIntToDecimalStringN(gStringVar2, req->fulfilled, STR_CONV_MODE_LEFT_ALIGN, 2);
    p = gStringVar2 + StringLength(gStringVar2);
    *p++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(p, req->quantity, STR_CONV_MODE_LEFT_ALIGN, 2);

    // STR_VAR_3 = reward
    p = gStringVar3;
    *p++ = CHAR_CURRENCY;
    p = ConvertIntToDecimalStringN(p, req->reward, STR_CONV_MODE_LEFT_ALIGN, 5);
    *p = EOS;
}

// VAR_0x8004 = slot index
// Decline request. Partial payout in VAR_RESULT.
void BerryJobBoard_DeclineRequest(void)
{
    struct BerryRequest *req = &GetBerryBoard()->requests[gSpecialVar_0x8004];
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

// VAR_0x8004 = slot index
// VAR_RESULT: 1 = player has enough berries, 0 = not enough
void BerryJobBoard_CheckBerryInBag(void)
{
    struct BerryRequest *req = &GetBerryBoard()->requests[gSpecialVar_0x8004];
    u16 needed = req->quantity - req->fulfilled;
    u16 count = CheckBagHasItem(req->berryItem, needed);

    gSpecialVar_Result = count ? 1 : 0;
}

// VAR_0x8004 = slot index
// Removes berries from bag, increments fulfilled.
// VAR_RESULT: 1=complete, 0=still in progress
void BerryJobBoard_DeliverBerries(void)
{
    struct BerryRequest *req = &GetBerryBoard()->requests[gSpecialVar_0x8004];
    u16 needed = req->quantity - req->fulfilled;

    RemoveBagItem(req->berryItem, needed);
    req->fulfilled += needed;

    gSpecialVar_Result = (req->fulfilled >= req->quantity) ? 1 : 0;
}

// VAR_0x8004 = slot index
// Pays reward, clears slot. VAR_RESULT = reward amount.
void BerryJobBoard_CollectReward(void)
{
    struct BerryRequest *req = &GetBerryBoard()->requests[gSpecialVar_0x8004];

    AddMoney(&gSaveBlock1Ptr->money, req->reward);
    gSpecialVar_Result = req->reward;

    // Clear the slot — will show as empty until next day refresh
    req->berryItem = ITEM_NONE;
    req->quantity = 0;
    req->fulfilled = 0;
    req->declined = FALSE;
    req->reward = 0;
}
