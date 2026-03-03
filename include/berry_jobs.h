#ifndef GUARD_BERRY_JOBS_H
#define GUARD_BERRY_JOBS_H

void BerryJobBoard_Refresh(void);
void BerryJobBoard_GetSlotState(void);
void BerryJobBoard_BufferRequestInfo(void);
void BerryJobBoard_DeclineRequest(void);
void BerryJobBoard_CheckBerryInBag(void);
void BerryJobBoard_DeliverBerries(void);
void BerryJobBoard_CollectReward(void);

#endif // GUARD_BERRY_JOBS_H
