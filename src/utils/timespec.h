/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2024, 2026  mr b0nk 500 (b0nk@b0nk.xyz)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Lesser General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
**************************************************************************/

#ifndef UTILS_TIMESPEC_H
#define UTILS_TIMESPEC_H 1

#include <ctime>

#include "utils/type_traits.h"

namespace lightspark
{

class TimeSpec
{
	friend class AVM1DateImpl;
	struct DontNormalizeTag {};
private:
	uint64_t sec;
	uint64_t nsec;
	constexpr TimeSpec(uint64_t secs, uint64_t nsecs, DontNormalizeTag) : sec(secs), nsec(nsecs) {}
public:
	static constexpr uint64_t msPerSec = 1000;
	static constexpr uint64_t usPerSec = 1000000;
	static constexpr uint64_t nsPerSec = 1000000000;
	static constexpr uint64_t nsPerMs = 1000000;
	static constexpr uint64_t nsPerUs = 1000;

	constexpr TimeSpec() : sec(0), nsec(0) {}
	constexpr TimeSpec(uint64_t secs, uint64_t nsecs) : sec(secs+(nsecs/nsPerSec)), nsec(nsecs%nsPerSec) {}

	static constexpr TimeSpec fromFloat(float secs) { return fromNs(secs * nsPerSec); }
	static constexpr TimeSpec fromFloatMs(float ms) { return fromNs(ms * nsPerMs); }
	static constexpr TimeSpec fromFloatUs(float us) { return fromNs(us * nsPerUs); }
	static constexpr TimeSpec fromSec(uint64_t sec) { return TimeSpec(sec, 0); }
	static constexpr TimeSpec fromMs(uint64_t ms) { return fromNs(ms * nsPerMs); }
	static constexpr TimeSpec fromUs(uint64_t us) { return fromNs(us * nsPerUs); }
	static constexpr TimeSpec fromNs(uint64_t ns) { return TimeSpec(ns / nsPerSec, ns % nsPerSec, DontNormalizeTag {}); }

	constexpr bool operator==(const TimeSpec& other) const { return sec == other.sec && nsec == other.nsec; }
	constexpr bool operator!=(const TimeSpec& other) const { return sec != other.sec || nsec != other.nsec; }
	constexpr bool operator>(const TimeSpec& other) const { return sec > other.sec || (sec == other.sec && nsec > other.nsec); }
	constexpr bool operator<(const TimeSpec& other) const { return sec < other.sec || (sec == other.sec && nsec < other.nsec); }
	constexpr bool operator>=(const TimeSpec& other) const { return sec > other.sec || (sec == other.sec && nsec >= other.nsec); }
	constexpr bool operator<=(const TimeSpec& other) const { return sec < other.sec || (sec == other.sec && nsec <= other.nsec); }

	TimeSpec operator-(const TimeSpec& other) const
	{
		bool negNs = nsec < other.nsec;
		return TimeSpec
		(
			sec - other.sec - negNs,
			(negNs ? nsec + nsPerSec : nsec) - other.nsec

		);
	}

	TimeSpec operator+(const TimeSpec& other) const
	{
		auto nsecs = nsec + other.nsec;
		bool addSec = nsecs >= nsPerSec;
		return TimeSpec
		(
			sec + other.sec + addSec,
			nsecs - (addSec ? nsPerSec : 0)
		);
	}

	template<typename T, EnableIf<std::is_integral<T>::value, bool> = false>
	TimeSpec operator*(const T& other) const
	{
		auto totalNsec = nsec * other;
		auto extraSec = totalNsec / nsPerSec;
		return TimeSpec
		(
			sec * other + extraSec,
			totalNsec % nsPerSec
		);
	}

	template<typename T, EnableIf<std::is_integral<T>::value, bool> = false>
	TimeSpec operator/(const T& other) const
	{
		TimeSpec ret(sec / other, nsec / other);
		TimeSpec extra(sec % other, nsec % other);
		ret.nsec += extra.toNs() / other;
		return ret;
	}

	TimeSpec& operator+=(const TimeSpec& other) { return *this = *this + other; }
	TimeSpec& operator-=(const TimeSpec& other) { return *this = *this - other; }
	template<typename T, EnableIf<std::is_integral<T>::value, bool> = false>
	TimeSpec& operator*=(const T& other) { return *this = *this * other; }
	template<typename T, EnableIf<std::is_integral<T>::value, bool> = false>
	TimeSpec& operator/=(const T& other) { return *this = *this / other; }

	TimeSpec absDiff(const TimeSpec& other) { return *this >= other ? *this - other : other - *this; }
	TimeSpec saturatingSub(const TimeSpec& other) { return *this >= other ? *this - other : TimeSpec(); }

	operator struct timespec() const
	{
		struct timespec ret;
		ret.tv_sec = sec;
		ret.tv_nsec = nsec;
		return ret;
	}

	constexpr double toFloat() const { return sec + nsec / double(nsPerSec); }
	constexpr double toSFloat() const { return int64_t(sec) + int64_t(nsec) / double(nsPerSec); }
	constexpr double toFloatMs() const
	{
		return sec * msPerSec + nsec / double(nsPerMs);
	}

	constexpr double toSFloatMs() const
	{
		return
		(
			int64_t(sec) * msPerSec +
			int64_t(nsec) / double(nsPerMs)
		);
	}

	constexpr double toFloatUs() const
	{
		return sec * usPerSec + nsec / double(nsPerUs);
	}

	constexpr double toSFloatUs() const
	{
		return
		(
			int64_t(sec) * usPerSec +
			int64_t(nsec) / double(nsPerUs)
		);
	}

	constexpr uint64_t toMs() const { return toNs() / nsPerMs; }
	constexpr uint64_t toUs() const { return toNs() / nsPerUs; }
	constexpr uint64_t toNs() const { return (sec * nsPerSec) + nsec; }
	constexpr int64_t toSNs() const { return (sec * nsPerSec) + nsec; }
	constexpr uint64_t toMsRound() const { return (toNs() + (nsPerMs / 2)) / nsPerMs; }
	constexpr uint64_t toUsRound() const { return (toNs() + (nsPerUs / 2)) / nsPerUs; }

	constexpr uint64_t getSecs() const { return sec; }
	constexpr uint64_t getNsecs() const { return nsec; }
};

};
#endif /* UTILS_TIMESPEC_H */
