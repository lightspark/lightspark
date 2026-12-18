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

#ifndef SCRIPTING_AVM1_ARG_UNPACK_H
#define SCRIPTING_AVM1_ARG_UNPACK_H 1

#include "backends/request.h"
#include "gc/ptr.h"
#include "scripting/avm1/object/object.h"
#include "scripting/avm1/toplevel/Number.h"
#include "scripting/avm1/value.h"
#include "tiny_string.h"
#include "utils/functional.h"
#include "utils/optional.h"
#include "utils/span.h"
#include "utils/type_traits.h"

// Inspired by `ARG_UNPACK`.

namespace lightspark
{

class AVM1Activation;

#define IDENTITY(...) __VA_ARGS__

#define TO_VALUE_ARGS \
	AVM1Activation& act, \
	const AVM1Value& value, \
	bool isStrict

#define GET_DEFAULT_VALUE_ARGS \
	AVM1Activation& act

#define TO_VALUE_DECL(type) \
	static type toValue(TO_VALUE_ARGS)
#define TRY_TO_VALUE_DECL(type) \
	static Optional<type> tryToValue(TO_VALUE_ARGS)
#define GET_DEFAULT_VALUE_DECL(type) \
	static type getDefaultValue(GET_DEFAULT_VALUE_ARGS)

#define TO_VALUE_DECL_T_COND(cond) \
	template<typename U = T, EnableIf<cond, bool> = false> \
	TO_VALUE_DECL(T)
#define TRY_TO_VALUE_DECL_T_COND(cond) \
	template<typename U = T, EnableIf<cond, bool> = false> \
	TRY_TO_VALUE_DECL(T)
#define GET_DEFAULT_VALUE_DECL_T_COND(cond) \
	template<typename U = T, EnableIf<cond, bool> = false> \
	GET_DEFAULT_VALUE_DECL(T)

#define TO_VALUE_BODY(type) \
	template<> \
	type AVM1ArgConverter<type, void>::toValue(TO_VALUE_ARGS)
#define TRY_TO_VALUE_BODY(type) \
	template<> \
	Optional<type> AVM1ArgConverter<type, void>::tryToValue(TO_VALUE_ARGS)
#define GET_DEFAULT_VALUE_BODY(type) \
	template<> \
	type AVM1ArgConverter<type, void>::getDefaultValue(GET_DEFAULT_VALUE_ARGS)

#define TO_VALUE_BODY_T_COND(cond) \
	template<typename T> \
	T AVM1ArgConverter \
	< \
		T, \
		EnableIf<cond> \
	>::toValue(TO_VALUE_ARGS)

#define TRY_TO_VALUE_BODY_T_COND(cond) \
	template<typename T> \
	Optional<T> AVM1ArgConverter \
	< \
		T, \
		EnableIf<cond> \
	>::tryToValue(TO_VALUE_ARGS)

#define GET_DEFAULT_VALUE_BODY_T_COND(cond) \
	template<typename T> \
	T AVM1ArgConverter \
	< \
		T, \
		EnableIf<cond> \
	>::getDefaultValue(GET_DEFAULT_VALUE_ARGS)

template<typename T, typename = void>
class AVM1ArgConverter
{
public:
	TO_VALUE_DECL(T)
	{
		return tryToValue
		(
			act,
			value,
			isStrict
		).valueOr(getDefaultValue(act));
	}

	TRY_TO_VALUE_DECL(T);
	GET_DEFAULT_VALUE_DECL(T);
};

TRY_TO_VALUE_BODY(AVM1Value)
{
	return value;
}

GET_DEFAULT_VALUE_BODY(AVM1Value)
{
	return AVM1Value::undefinedVal;
}

template<typename T>
class AVM1ArgConverter<_NGC<T>, void>
{
public:
	TO_VALUE_DECL(_NGC<T>)
	{
		if (value.isNullOrUndefined())
			return NullGc;
		if (isStrict && value.isPrimitive())
			return NullGc;
		return _MNGC(value.toObject(act)->as<T>());
	}

	GET_DEFAULT_VALUE_DECL(_NGC<T>)
	{
		return NullGc;
	}
};

template<>
class AVM1ArgConverter<_NGC<AVM1Object>, void>
{
public:
	TO_VALUE_DECL(_NGC<AVM1Object>)
	{
		if (value.isNullOrUndefined())
			return NullGc;
		if (isStrict && value.isPrimitive())
			return NullGc;
		return value.toObject(act);
	}

	GET_DEFAULT_VALUE_DECL(_NGC<AVM1Object>)
	{
		return NullGc;
	}
};

TRY_TO_VALUE_BODY(_GC<AVM1Object>)
{
	if (value.isNullOrUndefined())
		return {};
	if (isStrict && value.isPrimitive())
		return {};
	return value.toObject(act);
}

GET_DEFAULT_VALUE_BODY(_GC<AVM1Object>)
{
	auto& ctx = act.getGcCtx();
	return NEW_GC_PTR(ctx, AVM1Object(ctx, NullGc));
}

template<typename T>
class AVM1ArgConverter<T, EnableIf
<
	IsArith<T>::value &&
	!IsSame<T, bool>::value
>>
{
private:
	template<typename U>
	using IsSigned = std::is_signed<U>;
public:
	TO_VALUE_DECL(T)
	{
		return tryToValue
		(
			act,
			value,
			isStrict
		).valueOr(getDefaultValue(act));
	}

	#define VALUE_DEF_COND(cond, conv) \
		TRY_TO_VALUE_DECL_T_COND(IDENTITY(cond)) \
		{ \
			if (isStrict && !value.is<number_t>()) \
				return {}; \
			return value.conv(act); \
		} \
		GET_DEFAULT_VALUE_DECL_T_COND(IDENTITY(cond)) \
		{ \
			return AVM1Value::undefinedVal.conv(act); \
		}

	#define VALUE_DEF(type, conv) \
		VALUE_DEF_COND(IsSame<IDENTITY(U, type)>::value, conv)

	VALUE_DEF_COND(IsFloat<U>::value, toNumber);
	VALUE_DEF_COND(IsInt<U>::value && !IsSigned<U>::value, toUInt32);
	VALUE_DEF_COND(IsInt<U>::value && IsSigned<U>::value, toInt32);
	VALUE_DEF(uint16_t, toUInt16);
	VALUE_DEF(int16_t, toInt16);
	VALUE_DEF(uint8_t, toUInt8);
	VALUE_DEF(int8_t, toInt8);

	#undef VALUE_DEF
	#undef VALUE_DEF_COND
};

TRY_TO_VALUE_BODY(bool)
{
	if (isStrict && !value.is<bool>())
		return {};
	return value.toBool(act.getSwfVersion());
}

GET_DEFAULT_VALUE_BODY(bool)
{
	const auto& undefVal = AVM1Value::undefinedVal;
	return undefVal.toBool(act.getSwfVersion());
}

TRY_TO_VALUE_BODY(tiny_string)
{
	if (isStrict && !value.is<tiny_string>())
		return {};
	return value.toString(act);
}

GET_DEFAULT_VALUE_BODY(tiny_string)
{
	return AVM1Value::undefinedVal.toString(act);
}

TRY_TO_VALUE_BODY(RequestMethod)
{
	if (isStrict && !value.is<tiny_string>())
		return {};

	// NOTE: Methods seem to be case insensitive.
	auto str = value.toString(act);
	if (str.caselessEquals("get"))
		return RequestMethod::Get;
	else if (str.caselessEquals("post"))
		return RequestMethod::Post;
	return {};
}

#undef IDENTITY
#undef TO_VALUE_ARGS
#undef GET_DEFAULT_VALUE_ARGS
#undef TO_VALUE_DECL
#undef TRY_TO_VALUE_DECL
#undef GET_DEFAULT_VALUE_DECL
#undef TO_VALUE_BODY
#undef TRY_TO_VALUE_BODY
#undef GET_DEFAULT_VALUE_BODY
#undef TO_VALUE_BODY_T_COND
#undef TRY_TO_VALUE_BODY_T_COND
#undef GET_DEFAULT_VALUE_BODY_T_COND

#define AVM1_ARG_CHECK_RET(unpacker, ret) \
	if (!unpacker.isValid()) \
		return ret;

#define AVM1_ARG_CHECK(unpacker) \
	AVM1_ARG_CHECK_RET(unpacker, AVM1Value::undefinedVal)

#define AVM1_ARG_UNPACK AVM1ArgUnpacker(act, args)
#define AVM1_ARG_UNPACK_MULTIPLE AVM1_ARG_UNPACK.unpackArgs
#define AVM1_ARG_UNPACK_NAMED(unpacker) \
	AVM1ArgUnpacker unpacker(act, args)


class AVM1ArgUnpacker
{
private:
	template<typename T>
	using ArgConv = AVM1ArgConverter<T>;
	template<typename T>
	using ValueType = typename T::ValueType;
	template<typename F>
	using IsUnpackPred = CanInvokeR<bool, F, AVM1Value>;
	template<typename T, typename F>
	using IsUnpackFunc = CanInvokeR<T, F>;

	AVM1Activation& act;
	Span<const AVM1Value> args;
	size_t pos;
	bool valid;
	bool isStrict;
	bool definedOnly;
	bool canError;

	bool isValidArg(size_t i) const
	{
		return valid && i < args.size() &&
		(
			!definedOnly ||
			!args[i].isUndefined()
		);
	}

	template<typename F, EnableIf<IsUnpackPred<F>::value, bool> = false>
	bool isValidArg(size_t i, F&& func) const
	{
		return isValidArg(i) && func(args[i]);
	}
public:
	AVM1ArgUnpacker
	(
		AVM1Activation& _act,
		const Span<const AVM1Value>& _args
	) :
	act(_act),
	args(_args),
	pos(0),
	valid(true),
	isStrict(false),
	definedOnly(false),
	canError(true) {}

	bool isValid() const { return valid; }
	Span<const AVM1Value> getArgs() const { return args; }

	Optional<const AVM1Value&> operator[](size_t i) const
	{
		return tryAt(i);
	}

	Optional<const AVM1Value&> tryAt(size_t i) const
	{
		if (i >= args.getSize())
			return {};
		return makeOptionalRef(args[i]);
	}

	AVM1Value at(size_t i) const
	{
		return tryAt(i).valueOr(AVM1Value::undefinedVal);
	}

	Optional<const AVM1Value&> tryPeek() const { return (*this)[pos]; }
	AVM1Value peek() const
	{
		return tryPeek().valueOr(AVM1Value::undefinedVal);
	}

	AVM1ArgUnpacker& withStrict()
	{
		isStrict = true;
		return *this;
	}

	AVM1ArgUnpacker& withUnstrict()
	{
		isStrict = false;
		return *this;
	}

	AVM1ArgUnpacker& withDefinedOnly()
	{
		definedOnly = true;
		return *this;
	}

	AVM1ArgUnpacker& withoutDefinedOnly()
	{
		definedOnly = false;
		return *this;
	}

	AVM1ArgUnpacker& withError()
	{
		canError = true;
		return *this;
	}

	AVM1ArgUnpacker& withoutError()
	{
		canError = false;
		return *this;
	}

	AVM1ArgUnpacker& ifDefined() { return withDefinedOnly(); }
	AVM1ArgUnpacker& next(size_t i)
	{
		pos = std::min(pos + i, args.size());
		return *this;
	}

	AVM1ArgUnpacker& prev(size_t i)
	{
		pos = std::max<ssize_t>(pos - i, 0);
		return *this;
	}

	template<typename T = AVM1Value, EnableIf
	<
		!IsOptional<T>::value,
		bool
	> = false>
	T unpack() { return unpackAt<T>(pos++); }

	template<typename T = AVM1Value, typename U, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	T unpack(const U& defaultVal)
	{
		return unpackAt<T>(pos++, defaultVal);
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackFunc<T, F>
	>::value, bool> = false>
	T unpack(F&& func)
	{
		return unpackAt<T>(pos++, func);
	}

	template<typename T = AVM1Value, EnableIf
	<
		!IsOptional<T>::value,
		bool
	> = false>
	T unpackAt(size_t i)
	{
		return unpackAt<T>(i, [&]
		{
			return ArgConv<T>::getDefaultValue(act);
		});
	}

	template<typename T = AVM1Value, typename U, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	T unpackAt(size_t i, const U& defaultVal)
	{
		if (!isValidArg(i))
		{
			valid = !canError;
			return T(defaultVal);
		}

		return ArgConv<T>::toValue(act, args[i], isStrict);
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackFunc<T, F>
	>::value, bool> = false>
	T unpackAt(size_t i, F&& func)
	{
		if (!isValidArg(i))
		{
			valid = !canError;
			return func();
		}

		return ArgConv<T>::toValue(act, args[i], isStrict);
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>
	>::value, bool> = false>
	T unpackIf(F&& func)
	{
		return unpackAtIf<T>(pos++, func);
	}

	template<typename T = AVM1Value, typename F, typename U, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	T unpackIf(F&& func, const U& defaultVal)
	{
		return unpackAtIf<T>(pos++, func, defaultVal);
	}

	template<typename T = AVM1Value, typename F, typename F2, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>,
		IsUnpackFunc<T, F2>
	>::value, bool> = false>
	T unpackIf(F&& func, F2&& defaultFunc)
	{
		return unpackAtIf<T>(pos++, func, defaultFunc);
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>
	>::value, bool> = false>
	T unpackAtIf(size_t i, F&& func)
	{
		return unpackAtIf<T>(i, func, [&]
		{
			return ArgConv<T>::getDefaultValue(act);
		});
	}

	template<typename T = AVM1Value, typename F, typename U, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	T unpackAtIf(size_t i, F&& func, const U& defaultVal)
	{
		if (!isValidArg(i, func))
		{
			valid = !canError;
			return T(defaultVal);
		}

		return ArgConv<T>::toValue(act, args[i], isStrict);
	}

	template<typename T = AVM1Value, typename F, typename F2, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>,
		IsUnpackFunc<T, F2>
	>::value, bool> = false>
	T unpackAtIf(size_t i, F&& func, F2&& func2)
	{
		if (!isValidArg(i, func))
		{
			valid = !canError;
			return func2();
		}

		return ArgConv<T>::toValue(act, args[i], isStrict);
	}

	template<typename T = AVM1Value, EnableIf
	<
		!IsOptional<T>::value,
		bool
	> = false>
	T unpackIfDefined()
	{
		auto tmp = *this;
		return tmp.withDefinedOnly().unpack<T>();
	}

	template<typename T = AVM1Value, typename U = T, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	T unpackIfDefined(const U& defaultVal)
	{
		auto tmp = *this;
		return tmp.withDefinedOnly().unpack<T>(defaultVal);
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackFunc<T, F>
	>::value, bool> = false>
	T unpackIfDefined(F&& func)
	{
		auto tmp = *this;
		return tmp.withDefinedOnly().unpack<T>(func);
	}

	template<typename T = AVM1Value>
	T unpackNoError()
	{
		auto tmp = *this;
		return tmp.withoutError().unpack<T>();
	}

	template<typename T = AVM1Value>
	AVM1ArgUnpacker& unpackArgs(T& value) { return (*this)(value); }
	template<typename T = AVM1Value, typename... Args>
	AVM1ArgUnpacker& unpackArgs(T& value, Args&&... args)
	{
		return (*this)(value).unpackArgs(std::forward<Args>(args)...);
	}

	template<typename... Args>
	AVM1ArgUnpacker& unpackArgsNoError(Args&&... args)
	{
		auto tmp = *this;
		return tmp.withoutError().unpackArgs(std::forward<Args>(args)...);
	}

	template<typename T = AVM1Value>
	Optional<T> tryUnpack() { return tryUnpackAt<T>(pos++); }

	template<typename T = AVM1Value>
	Optional<T> tryUnpackAt(size_t i)
	{
		if (!valid || i >= args.size())
			return {};
		return ArgConv<T>::tryToValue(act, args[i], isStrict);
	}

	template<typename T = AVM1Value, typename F, EnableIf
	<
		IsUnpackPred<F>::value,
		bool
	> = false>
	Optional<T> tryUnpackIf(F&& func)
	{
		return tryUnpackAtIf<T>(pos++, func);
	}

	template<typename T = AVM1Value, typename F, EnableIf
	<
		IsUnpackPred<F>::value,
		bool
	> = false>
	Optional<T> tryUnpackAtIf(size_t i, F&& func)
	{
		if (!valid || i >= args.size() || !func(args[i]))
			return {};
		return ArgConv<T>::tryToValue(act, args[i], isStrict);
	}

	template<typename T = AVM1Value>
	Optional<T> tryUnpackIfDefined()
	{
		auto tmp = *this;
		return tmp.withDefinedOnly().tryUnpack<T>();
	}

	template<typename T = AVM1Value, EnableIf
	<
		!IsOptional<T>::value,
		bool
	> = false>
	AVM1ArgUnpacker& operator()(T& value)
	{
		return (*this)(value, [&]
		{
			return ArgConv<T>::getDefaultValue(act);
		});
	}

	template<typename T = AVM1Value, typename U, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value, const U& defaultVal)
	{
		value = unpack<T>(defaultVal);
		return *this;
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackFunc<T, F>
	>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value, F&& func)
	{
		value = unpack<T>(func);
		return *this;
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>
	>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value, F&& func)
	{
		value = unpackIf<T>(func);
		return *this;
	}

	template<typename T = AVM1Value, typename F, typename U, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>,
		Neg<IsUnpackFunc<T, U>>
	>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value, F&& func, const U& defVal)
	{
		value = unpackIf<T>(func, defVal);
		return *this;
	}

	template<typename T = AVM1Value, typename F, typename F2, EnableIf<Conj
	<
		Neg<IsOptional<T>>,
		IsUnpackPred<F>,
		IsUnpackFunc<T, F2>
	>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value, F&& func, F2&& func2)
	{
		value = unpackIf<T>(func, func2);
		return *this;
	}

	template<typename T, EnableIf<IsOptional<T>::value, bool> = false>
	T unpack() { return tryUnpack<ValueType<T>>(); }
	template<typename T, EnableIf<IsOptional<T>::value, bool> = false>
	T unpackAt(size_t i) { return tryUnpackAt<ValueType<T>>(i); }

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		IsOptional<T>,
		IsUnpackFunc<T, F>
	>::value, bool> = false>
	T unpackIf(F&& func)
	{
		return tryUnpackIf<ValueType<T>>(func);
	}

	template<typename T = AVM1Value, typename F, EnableIf<Conj
	<
		IsOptional<T>,
		IsUnpackFunc<T, F>
	>::value, bool> = false>
	T unpackAtIf(size_t i, F&& func)
	{
		return tryUnpackAtIf<ValueType<T>>(i, func);
	}

	template<typename T, EnableIf<IsOptional<T>::value, bool> = false>
	Optional<typename T::ValueType> unpackIfDefined()
	{
		using ValType = typename T::ValueType;
		return tryUnpackIf<ValType>([&](const AVM1Value& value)
		{
			return !value.is<UndefinedVal>();
		});
	}

	template<typename T, EnableIf<IsOptional<T>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value)
	{
		value = tryUnpack<ValueType<T>>();
		return *this;
	}

	template<typename T, typename F, EnableIf<Conj
	<
		IsOptional<T>,
		IsUnpackPred<F>
	>::value, bool> = false>
	AVM1ArgUnpacker& operator()(T& value, F&& func)
	{
		value = tryUnpackIf<ValueType<T>>(func);
		return *this;
	}
};

}
#endif /* SCRIPTING_AVM1_ARG_UNPACK_H */
