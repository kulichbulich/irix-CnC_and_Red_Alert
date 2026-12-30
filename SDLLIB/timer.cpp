#include "timer.h"

#include "hal/time.h"

bool TimerSystemOn = false;

// TimerClass/CountDownTimerClass are mostly used by TD
// (RA has it's own impl)
TimerClass::TimerClass(BaseTimerEnum timer, bool start) : Accumulated(0), Started(0), TickType(timer)
{
	if(start && TimerSystemOn)
        Start();
}

long TimerClass::Set(long value, bool start)
{
	Started = 0;
	Accumulated = value;
	if(start)
        return Start();

	return Time();
}

long TimerClass::Start(void)
{
    if(!Started)
        Started = Get_Ticks() + 1;
    return Time();
}

long TimerClass::Time(void)
{
	if(Started)
    {
		long ticks = Get_Ticks();
		Accumulated += ticks - (Started-1);
		Started = ticks+1;
	}
	return Accumulated;
}

long TimerClass::Get_Ticks(void)
{
	if(WindowsTimer && TickType == BT_SYSTEM) // BT_USER seems unused
		return WindowsTimer->Get_System_Tick_Count();

	return 0;
}

CountDownTimerClass::CountDownTimerClass(BaseTimerEnum timer, long set, bool on) : TimerClass(timer, on)
{
	Set(set, on);
}

CountDownTimerClass::CountDownTimerClass(BaseTimerEnum timer, bool on) : TimerClass(timer, false), DelayTime(0)
{
	if(on)
        Start();
}

long CountDownTimerClass::Set(long value, bool start)
{
	DelayTime = value;
	TimerClass::Reset(start);
	return Time();
}

long CountDownTimerClass::Time(void)
{
	long ticks = DelayTime - TimerClass::Time();

	if(ticks < 0)
		ticks = 0;

	return ticks;
}

// The original used a multimedia timer that incremented a counter. Calculating
// the count from the clock is exact for every frequency and needs no thread.
WinTimerClass::WinTimerClass(unsigned freq, bool partial) : Frequency(freq), StartTime(hal_ticks_us())
{
	TimerSystemOn = true;

    // TickCount is a completely different type to TimerClass (TTimerClass<SystemTimerClass>)
    //if(!partial)
    //    TickCount.Start();
}

WinTimerClass::~WinTimerClass()
{
	TimerSystemOn = false;
}

unsigned WinTimerClass::Get_System_Tick_Count(void)
{
    return (unsigned)((hal_ticks_us() - StartTime) * Frequency / 1000000);
}

uint32_t Get_Time_Ms()
{
    return hal_ticks_ms();
}
