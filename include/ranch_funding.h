#ifndef GUARD_RANCH_FUNDING_H
#define GUARD_RANCH_FUNDING_H

void RanchFunding_CheckWeekReset(void);
void RanchFunding_GetTarget(void);
void RanchFunding_GetAmountRemaining(void);
void RanchFunding_PayFunds(void);
void RanchFunding_GetRewardType(void);
void RanchFunding_ClaimReward(void);
void RanchFunding_ClaimRewardMon(void);
void RanchFunding_InitFirstWeek(void);

#endif // GUARD_RANCH_FUNDING_H
