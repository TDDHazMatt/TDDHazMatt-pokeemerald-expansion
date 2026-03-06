#include "global.h"
#include "event_data.h"
#include "fake_rtc.h"
#include "daycare.h"
#include "constants/rtc.h"

// Special: SleepUntilTimeOfDay
// VAR_0x8004 = time of day index (TIME_MORNING, TIME_DAY, TIME_EVENING, TIME_NIGHT)
void SleepUntilTimeOfDay(void)
{
    u16 timeOfDay = gSpecialVar_0x8004;

    // Capture current time before sleeping
    struct SiiRtcInfo *rtc = FakeRtc_GetCurrentTime();
    u32 beforeMinutes = 0;
    if (rtc != NULL)
        beforeMinutes = ((u32)rtc->day * 24 * 60) + ((u32)rtc->hour * 60) + (u32)rtc->minute;

    switch (timeOfDay)
    {
    case TIME_MORNING:
        FakeRtc_ForwardTimeTo(MORNING_HOUR_BEGIN, 0, 0);
        break;
    case TIME_DAY:
        FakeRtc_ForwardTimeTo(DAY_HOUR_BEGIN, 0, 0);
        break;
    case TIME_EVENING:
        FakeRtc_ForwardTimeTo(EVENING_HOUR_BEGIN, 0, 0);
        break;
    case TIME_NIGHT:
        FakeRtc_ForwardTimeTo(NIGHT_HOUR_BEGIN, 0, 0);
        break;
    }

    // Calculate elapsed minutes from sleep and apply to daycare egg timers
    rtc = FakeRtc_GetCurrentTime();
    if (rtc != NULL)
    {
        u32 afterMinutes = ((u32)rtc->day * 24 * 60) + ((u32)rtc->hour * 60) + (u32)rtc->minute;
        u32 elapsed = 0;
        if (afterMinutes >= beforeMinutes)
            elapsed = afterMinutes - beforeMinutes;
        else
            elapsed = (24 * 60) - beforeMinutes + afterMinutes; // wrapped past midnight

        if (elapsed > 0)
            Daycare_ApplyElapsedTime(elapsed);
    }
}
