/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2025-2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#ifndef SCRIPTING_AVM1_ECMA_CONV_H
#define SCRIPTING_AVM1_ECMA_CONV_H 1

#include <cmath>
#include <limits>

#include "utils/type_traits.h"

// Based on Ruffle's `ecma_conversions` crate.

namespace lightspark
{

#define USE_REM_EUCLID
#ifdef USE_REM_EUCLID
template<typename T, EnableIf<IsFloat<T>::value, bool> = false>
constexpr T remEuclid(const T& a, const T& b)
{
	auto ret = std::fmod(a, b);
	return ret < T(0) ? ret + std::fabs(b) : ret;
}

template<typename T, EnableIf<Conj
<
	IsInt<T>,
	std::is_signed<T>
>::value, bool> = false>
constexpr T remEuclid(const T& a, const T& b)
{
	auto ret = a % b;
	return ret < T(0) ? ret + abs(b) : ret;
}

template<typename T, EnableIf<Conj
<
	IsInt<T>,
	Neg<std::is_signed<T>>
>::value, bool> = false>
constexpr T remEuclid(const T& a, const T& b)
{
	return a % b;
}

template<typename T, typename U, EnableIf<Conj
<
	IsInt<T>,
	IsFloat<U>
>::value, bool> = false>
T toInt(const U& val)
{
	constexpr auto maxVal = std::numeric_limits<std::make_unsigned_t<T>>::max();
	return std::isfinite(val) ? remEuclid
	(
		std::trunc(val),
		U(maxVal) + 1
	) : 0;
}
#else
template<typename T, typename U, EnableIf<Conj
<
	IsFloat<U>,
	IsInt<T>,
	std::is_signed<T>
>::value, bool> = false>
T toInt(const U& val)
{
	constexpr auto maxUVal = std::numeric_limits<std::make_unsigned_t<T>>::max();
	constexpr auto maxVal = std::numeric_limits<T>::max();
	constexpr auto minVal = std::numeric_limits<T>::min();

	if (!std::isfinite(val) || val == U(0))
		return 0;

	auto posInt = std::floor(std::fabs(val));
	if (posInt > maxUVal)
		posInt = std::fmod(posInt, U(maxUVal) + 1);

	if (posInt < U(maxVal) + 1)
		return val < U(0) ? -posInt : posInt;

	T ret(posInt - U(maxVal) + 1);
	return val < U(0) ? minVal - ret : minVal + ret;
}

template<typename T, typename U, EnableIf<Conj
<
	IsFloat<U>,
	IsInt<T>,
	Neg<std::is_signed<T>>
>::value, bool> = false>
T toInt(const U& val)
{
	constexpr auto maxVal = std::numeric_limits<T>::max();

	if (!std::isfinite(val) || val == U(0))
		return 0;

	auto ret = std::floor(std::fabs(val));
	return ret > maxVal ? std::fmod(ret, U(maxVal) + 1) : ret;
}
#endif

}
#endif /* SCRIPTING_AVM1_ECMA_CONV_H */
