#include "global.h"
#include "event_data.h"
#include "fake_rtc.h"
#include "constants/rtc.h"

// Special: SleepUntilTimeOfDay
// VAR_0x8004 = time of day index (TIME_MORNING, TIME_DAY, TIME_EVENING, TIME_NIGHT)
void SleepUntilTimeOfDay(void)
{
    u16 timeOfDay = gSpecialVar_0x8004;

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
}
