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

#ifndef UTILS_FUNCTIONAL_H
#define UTILS_FUNCTIONAL_H 1

#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>

#include "utils/type_traits.h"

namespace lightspark
{

// Based on EASTL's implementation of `invoke()`.
namespace Detail
{

#define INVOKE_FUNC(args, expr) constexpr auto invokeImpl args noexcept \
( \
	noexcept(expr) \
) -> decltype(expr) \
{ \
	return expr; \
}

template
<
	typename R,
	typename C,
	typename T,
	typename... Args,
	EnableIf<std::is_base_of<C, Decay<T>>::value, bool> = false
>
INVOKE_FUNC
(
	(R C::*ptmf, T&& obj, Args&&... args),
	(std::forward<T>(obj).*ptmf)(std::forward<Args>(args)...)
);

template<typename F, typename... Args>
INVOKE_FUNC
(
	(F&& func, Args&&... args),
	std::forward<F>(func)(std::forward<Args>(args)...)
);

template
<
	typename R,
	typename C,
	typename T,
	typename... Args,
	EnableIf<!std::is_base_of<C, Decay<T>>::value, bool> = false
>
INVOKE_FUNC
(
	(R C::*ptmf, T&& obj, Args&&... args),
	((*std::forward<T>(obj)).*ptmf)(std::forward<Args>(args)...)
);

template<typename R, typename C, typename T, EnableIf<std::is_base_of
<
	C,
	Decay<T>
>::value, bool> = false>
INVOKE_FUNC((R C::*member, T&& obj), std::forward<T>(obj).*member);

template<typename R, typename C, typename T, EnableIf<!std::is_base_of
<
	C,
	Decay<T>
>::value, bool> = false>
INVOKE_FUNC((R C::*member, T&& obj), std::forward<T>(obj).*member);

#undef INVOKE_FUNC

template<typename F, typename = void, typename... Args>
struct InvokeRetImpl {};
template<typename F, typename... Args>
struct InvokeRetImpl<F, VoidT<decltype(invokeImpl
(
	std::declval<F>(),
	std::declval<Args>()...
))>, Args...>
{
	using Type = decltype(invokeImpl
	(
		std::declval<F>(),
		std::declval<Args>()...
	));

	using type = Type;
};

template<typename F, typename = void, typename... Args>
struct CanInvokeImpl : public std::false_type {};
template<typename F, typename... Args>
struct CanInvokeImpl<F, VoidT<typename InvokeRetImpl
<
	F,
	void,
	Args...
>::type>, Args...> : public std::true_type {};

template<typename R, typename F, typename = void, typename... Args>
struct CanInvokeRImpl : std::false_type {};
template<typename R, typename F, typename... Args>
struct CanInvokeRImpl<R, F, VoidT<typename InvokeRetImpl
<
	F,
	void,
	Args...
>::type>, Args...> : public Disj<CanConvert<typename InvokeRetImpl
<
	F,
	void,
	Args...
>::type, R>, IsSame<RemoveCV<R>, void>> {};

}

template<typename F, typename... Args>
using InvokeRet = typename Detail::InvokeRet<F, void, Args...>::type;

template<typename F, typename... Args>
constexpr InvokeRet<F, Args...> invoke(F&& func, Args&&... args)
{
	return Detail::invokeImpl
	(
		std::forward<F>(func),
		std::forward<Args>(args)...
	);
}

template<typename F, typename... Args>
using CanInvoke = Detail::CanInvokeImpl<F, void, Args...>;
template<typename R, typename F, typename... Args>
using CanInvokeR = Detail::CanInvokeRImpl<R, F, void, Args...>;

}
#endif /* UTILS_FUNCTIONAL_H */
