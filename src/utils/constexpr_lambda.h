/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#ifndef UTILS_CONSTEXPR_LAMBDA_H
#define UTILS_CONSTEXPR_LAMBDA_H 1

#include <utility>

#include "utils/type_traits.h"

// An implementation of constexpr, non-capturing lambda functions,
// compatible with C++11.
//
// Prior to C++17, lambdas weren't considered literals, and thus can't
// be used in constexpr functions.
//
// The trick is to define the function as a static member of a struct
// inside a lambda, have it return an instance of that struct, then get
// the function by using the return type of the lambda.
//
// The problem is that you can't just pass the lambda as-is to a
// constexpr function, due to non-literal types not being allowed in
// constexpr functions.
//
// To solve this, we can pass a `nullptr` with the same type as the
// lambda.
//
// NOTE: It has to be a `nullptr` because getting the address of an
// rvalue reference isn't allowed.
namespace lightspark::Detail
{

template<typename F, typename... Args>
using InvokeRet = decltype(std::declval<F>()(std::declval<Args>()...));

template<typename F>
constexpr decltype(&InvokeRet<F>::func) makeFunc(F*)
{
	return InvokeRet<F>::func;
}

template<typename F>
static Decay<F*> nullAddrOf(F&&)
{
	return nullptr;
}

}

#define CONSTEXPR_LAMBDA_TYPE_ATTRS(attrs, type, _func) \
	Detail::makeFunc(true ? nullptr : Detail::nullAddrOf([] \
	{ \
		struct tmp { static attrs type func _func }; \
		return tmp {}; \
	}))

#define CONSTEXPR_LAMBDA_TYPE(type, _func) \
	CONSTEXPR_LAMBDA_TYPE_ATTRS(, type, _func)

#define CONSTEXPR_LAMBDA(_func) CONSTEXPR_LAMBDA_TYPE(auto, _func)

#define TRUE_CONSTEXPR_LAMBDA_TYPE(type, _func) \
	CONSTEXPR_LAMBDA_TYPE_ATTRS(constexpr, type, _func)

#define TRUE_CONSTEXPR_LAMBDA(_func) \
	TRUE_CONSTEXPR_LAMBDA_TYPE(auto, _func)

#endif /* UTILS_CONSTEXPR_LAMBDA_H */
