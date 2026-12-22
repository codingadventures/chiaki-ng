// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#ifndef CHIAKI_PRESENTSTATS_H
#define CHIAKI_PRESENTSTATS_H

#include <algorithm>
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>

/**
 * App-side presentation numbers over a short sliding window. Times are monotonic us.
 * Ends at the submit call: compositor and panel delay are not included.
 */
class PresentStats
{
public:
	struct Snapshot
	{
		bool valid = false; // false until a frame was submitted inside the window
		int64_t delay_us = 0; // newest frame, decode to submit return
		int64_t delay_p95_us = 0;
		int64_t pacing_us = 0; // mean deliberate wait
		double skipped_percent = 0.0; // decoded but replaced before any submit
	};

	explicit PresentStats(int64_t window_us = 2000000) : window_us(window_us) {}

	void frameDecoded(int64_t now_us)
	{
		std::lock_guard<std::mutex> lock(mutex);
		decoded.push_back(now_us);
		prune(now_us);
	}

	void frameSkipped(int64_t now_us)
	{
		std::lock_guard<std::mutex> lock(mutex);
		skipped.push_back(now_us);
		prune(now_us);
	}

	void frameSubmitted(int64_t now_us, int64_t delay_us, int64_t pacing_us)
	{
		std::lock_guard<std::mutex> lock(mutex);
		submitted.push_back({now_us, std::max<int64_t>(0, delay_us), std::max<int64_t>(0, pacing_us)});
		prune(now_us);
	}

	Snapshot snapshot(int64_t now_us)
	{
		std::lock_guard<std::mutex> lock(mutex);
		prune(now_us);
		Snapshot r;
		if(!decoded.empty())
			r.skipped_percent = std::min(100.0, 100.0 * skipped.size() / decoded.size());
		if(submitted.empty())
			return r;
		std::vector<int64_t> delays;
		delays.reserve(submitted.size());
		int64_t pacing_sum = 0;
		for(const Submit &s : submitted)
		{
			delays.push_back(s.delay_us);
			pacing_sum += s.pacing_us;
		}
		// Same index as lab/pacing.py, so the overlay and the log agree
		const auto p95 = delays.begin() + static_cast<std::ptrdiff_t>(0.95 * (delays.size() - 1));
		std::nth_element(delays.begin(), p95, delays.end());
		r.valid = true;
		r.delay_us = submitted.back().delay_us;
		r.delay_p95_us = *p95;
		r.pacing_us = pacing_sum / static_cast<int64_t>(submitted.size());
		return r;
	}

private:
	struct Submit
	{
		int64_t time_us;
		int64_t delay_us;
		int64_t pacing_us;
	};

	void prune(int64_t now_us)
	{
		const int64_t cutoff = now_us - window_us;
		while(!decoded.empty() && decoded.front() < cutoff)
			decoded.pop_front();
		while(!skipped.empty() && skipped.front() < cutoff)
			skipped.pop_front();
		while(!submitted.empty() && submitted.front().time_us < cutoff)
			submitted.pop_front();
	}

	const int64_t window_us;
	std::mutex mutex;
	std::deque<int64_t> decoded;
	std::deque<int64_t> skipped;
	std::deque<Submit> submitted;
};

#endif // CHIAKI_PRESENTSTATS_H
