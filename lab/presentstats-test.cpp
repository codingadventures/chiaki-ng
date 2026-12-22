// c++ -std=c++17 -Wall -Wextra -Igui/include lab/presentstats-test.cpp -o /tmp/t && /tmp/t
#include "presentstats.h"
#include <cstdio>

static int failures;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while(0)

int main()
{
	PresentStats s;
	CHECK(!s.snapshot(0).valid);
	// 100 frames, 10 ms apart, delays 1..100 ms, every tenth one skipped as well
	for(int i = 0; i < 100; i++)
	{
		const int64_t t = i * 10000;
		s.frameDecoded(t);
		if(i % 10 == 0)
			s.frameSkipped(t);
		s.frameSubmitted(t, (i + 1) * 1000, i % 2 ? 4000 : 0);
	}
	auto r = s.snapshot(1000000);
	CHECK(r.valid);
	CHECK(r.delay_us == 100000);
	CHECK(r.delay_p95_us == 95000);
	CHECK(r.pacing_us == 2000);
	CHECK(r.skipped_percent > 9.99 && r.skipped_percent < 10.01);
	// Only the last ten samples remain in the window
	r = s.snapshot(2900000);
	CHECK(r.valid && r.delay_p95_us == 99000);
	// A stalled stream must not keep showing old numbers
	r = s.snapshot(5000000);
	CHECK(!r.valid && r.skipped_percent == 0.0);
	// Clock granularity must not produce negative values
	s.frameSubmitted(5000000, -5, -5);
	r = s.snapshot(5000000);
	CHECK(r.valid && r.delay_us == 0 && r.pacing_us == 0);
	std::puts(failures ? "presentstats FAILED" : "presentstats OK");
	return failures != 0;
}
