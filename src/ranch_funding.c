#include "global.h"
#include "ranch_funding.h"
#include "event_data.h"
#include "money.h"
#include "rtc.h"
#include "string_util.h"
#include "item.h"
#include "constants/items.h"
#include "constants/siirtc.h"

// ──────────────────────────────────────────────
// Configuration
// ──────────────────────────────────────────────

#define FUNDING_BASE_TARGET   5000
#define FUNDING_INCREMENT      500
#define FUNDING_MAX_TARGET   15000

// Reward table — indexed by completedWeeks tier.
// Easy to extend or modify later.
static const u16 sWeeklyRewards[] = {
    [0]  = ITEM_SUPER_POTION,
    [1]  = ITEM_SUPER_POTION,
    [2]  = ITEM_SUPER_POTION,
    [3]  = ITEM_HYPER_POTION,
    [4]  = ITEM_HYPER_POTION,
    [5]  = ITEM_HYPER_POTION,
    [6]  = ITEM_FULL_RESTORE,
    [7]  = ITEM_FULL_RESTORE,
    [8]  = ITEM_FULL_RESTORE,
    [9]  = ITEM_RARE_CANDY,
    [10] = ITEM_RARE_CANDY,
    [11] = ITEM_RARE_CANDY,
    [12] = ITEM_PP_UP,
};

#define REWARD_TABLE_SIZE ARRAY_COUNT(sWeeklyRewards)

// ──────────────────────────────────────────────
// Helpers
// ──────────────────────────────────────────────

static struct RanchFunding *GetFunding(void)
{
    return &gSaveBlock1Ptr->ranchFunding;
}

static u16 CalcTarget(u8 completedWeeks)
{
    u32 target = FUNDING_BASE_TARGET + (u32)completedWeeks * FUNDING_INCREMENT;
    if (target > FUNDING_MAX_TARGET)
        target = FUNDING_MAX_TARGET;
    return (u16)target;
}

static u16 GetRewardItem(u8 completedWeeks)
{
    if (completedWeeks >= REWARD_TABLE_SIZE)
        return sWeeklyRewards[REWARD_TABLE_SIZE - 1];
    return sWeeklyRewards[completedWeeks];
}

// ──────────────────────────────────────────────
// Specials
// ──────────────────────────────────────────────

// Called when player talks to Mom.
// Checks if a new week has started and resets if so.
// VAR_RESULT:
//   0 = funding system not yet activated (FLAG_RANCH_FUNDING_ACTIVE not set)
//   1 = accepting funds (amountPaid < weekTarget)
//   2 = fully paid, reward ready (amountPaid >= weekTarget && !rewardClaimed)
//   3 = already done this week (rewardClaimed == TRUE)
void RanchFunding_CheckWeekReset(void)
{
    struct RanchFunding *f = GetFunding();

    if (!FlagGet(FLAG_RANCH_FUNDING_ACTIVE))
    {
        gSpecialVar_Result = 0;
        return;
    }

    // Check for week reset: resets on the first Sunday (WEEKDAY_SUN, hour 0+)
    // that occurs AFTER the reward has been claimed.
    if (f->rewardClaimed)
    {
        u16 today = RtcGetLocalDayCount();
        enum Weekday dow = GetDayOfWeek();

        // Reset if it's Sunday and at least one day has passed since reward was claimed
        // (lastResetDay is updated when reward week started, so today > lastResetDay
        //  ensures we don't reset on the same Sunday the system was initialized)
        if (dow == WEEKDAY_SUN && today > f->lastResetDay)
        {
            f->completedWeeks++;
            if (f->completedWeeks > 255)
                f->completedWeeks = 255;
            f->weekTarget = CalcTarget(f->completedWeeks);
            f->amountPaid = 0;
            f->rewardClaimed = FALSE;
            f->lastResetDay = today;
        }
    }

    // Determine current state
    if (f->rewardClaimed)
        gSpecialVar_Result = 3;
    else if (f->amountPaid >= f->weekTarget)
        gSpecialVar_Result = 2;
    else
        gSpecialVar_Result = 1;
}

// Buffers week target into gStringVar1. VAR_RESULT = raw target value.
void RanchFunding_GetTarget(void)
{
    struct RanchFunding *f = GetFunding();
    ConvertIntToDecimalStringN(gStringVar1, f->weekTarget, STR_CONV_MODE_LEFT_ALIGN, 5);
    gSpecialVar_Result = f->weekTarget;
}

// Buffers remaining amount into gStringVar1. VAR_RESULT = raw remaining value.
void RanchFunding_GetAmountRemaining(void)
{
    struct RanchFunding *f = GetFunding();
    u16 remaining = 0;

    if (f->amountPaid < f->weekTarget)
        remaining = f->weekTarget - f->amountPaid;

    ConvertIntToDecimalStringN(gStringVar1, remaining, STR_CONV_MODE_LEFT_ALIGN, 5);
    gSpecialVar_Result = remaining;
}

// Attempts to pay the full remaining amount toward the weekly target.
// Only accepts complete payments — rejects if player can't afford it.
// VAR_RESULT:
//   0 = player doesn't have enough money
//   1 = fully paid
void RanchFunding_PayFunds(void)
{
    struct RanchFunding *f = GetFunding();
    u32 remaining;

    if (f->amountPaid >= f->weekTarget)
    {
        gSpecialVar_Result = 1;
        return;
    }

    remaining = f->weekTarget - f->amountPaid;

    if (GetMoney(&gSaveBlock1Ptr->money) < remaining)
    {
        gSpecialVar_Result = 0;
        return;
    }

    RemoveMoney(&gSaveBlock1Ptr->money, remaining);
    f->amountPaid = f->weekTarget;
    gSpecialVar_Result = 1;
}

// Gives the reward item for the current week.
// VAR_RESULT: 1 = success, 0 = bag is full
void RanchFunding_ClaimReward(void)
{
    struct RanchFunding *f = GetFunding();
    u16 item = GetRewardItem(f->completedWeeks);

    if (!CheckBagHasSpace(item, 1))
    {
        gSpecialVar_Result = 0;
        return;
    }

    AddBagItem(item, 1);
    CopyItemName(item, gStringVar1);
    f->rewardClaimed = TRUE;
    gSpecialVar_Result = 1;
}

// Called when player first opts in to the funding system.
// Sets initial state and FLAG_RANCH_FUNDING_ACTIVE.
void RanchFunding_InitFirstWeek(void)
{
    struct RanchFunding *f = GetFunding();

    f->weekTarget = FUNDING_BASE_TARGET;
    f->amountPaid = 0;
    f->completedWeeks = 0;
    f->rewardClaimed = FALSE;
    f->lastResetDay = RtcGetLocalDayCount();

    FlagSet(FLAG_RANCH_FUNDING_ACTIVE);
}
