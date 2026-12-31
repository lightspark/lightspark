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

#ifndef SCRIPTING_AVM1_VALUE_H
#define SCRIPTING_AVM1_VALUE_H 1

#include <iosfwd>

#include "gc/ptr.h"
#include "scripting/avm1/ecma_conv.h"
#include "swftypes.h"
#include "tiny_string.h"
#include "utils/visitor.h"

// Based on Ruffle's `avm1::Value`.

namespace lightspark
{

class AVM1Activation;
class AVM1Function;
class AVM1MovieClip;
class AVM1MovieClipRef;
class AVM1Null;
class AVM1Object;
class AVM1String;
class AVM1Undefined;
class MovieClip;
template<typename T>
class Optional;

using number_t = double;

// Used by `visit()`.
struct InvalidVal {};
struct UndefinedVal {};
struct NullVal {};

#define USE_STRING_ID
// TODO: Make this more like `asAtom`, but without `asAtomHandler`.
class AVM1Value
{
public:
	enum class Type
	{
		Invalid,
		Undefined,
		Null,
		Bool,
		Number,
		String,
		Object,
		MovieClip,
	};
private:
	template<typename T>
	using _IsInt = Conj<IsInt<T>, Neg<IsSame<T, bool>>>;

	template<typename T>
	using IsPrimitive = Neg<Disj
	<
		IsSame<T, AVM1Object>,
		IsSame<T, AVM1MovieClipRef>
	>>;

	Type type;
	union
	{
		bool _bool;
		number_t num;
		#ifdef USE_STRING_ID
		uint32_t str;
		#else
		tiny_string str;
		#endif
		_GC<AVM1Object> obj;
		_GC<AVM1MovieClipRef> clip;
	};
public:
	AVM1Value() : type(Type::Invalid) {}
	AVM1Value(const AVM1Value& other);
	AVM1Value(const Type& _type) : type(_type)
	{
		assert(type == Type::Undefined || type == Type::Null);
	}

	AVM1Value(const UndefinedVal&) : type(Type::Undefined) {}
	AVM1Value(const NullVal&) : type(Type::Null) {}
	AVM1Value(bool boolVal) : type(Type::Bool), _bool(boolVal) {}
	AVM1Value(number_t _num) : type(Type::Number), num(_num) {}
	#ifdef USE_STRING_ID
	AVM1Value(uint32_t strID) : type(Type::String), str(strID) {}
	AVM1Value(const tiny_string& _str);
	#else
	AVM1Value(const tiny_string& _str) : type(Type::String), str(_str) {}
	#endif
	AVM1Value(const _GC<AVM1Object>& _obj) : type(Type::Object), obj(_obj) {}
	AVM1Value(const _GC<const AVM1Object>& _obj) : AVM1Value(_obj.constCast()) {}
	template<typename T, EnableIf<Conj
	<
		// NOTE: This is needed here to allow for forward declaring
		// `AVM1MovieClipRef`.
		Neg<IsSame<T, AVM1MovieClipRef>>,
		std::is_base_of<AVM1Object, T>
	>::value, bool> = false>
	AVM1Value(const _GC<T>& _obj) :
	type(Type::Object),
	obj(_obj.template cast<AVM1Object>()) {}

	template<typename T, EnableIf<Conj
	<
		// NOTE: This is needed here to allow for forward declaring
		// `AVM1MovieClipRef`.
		Neg<IsSame<T, AVM1MovieClipRef>>,
		std::is_base_of<AVM1Object, T>
	>::value, bool> = false>
	AVM1Value(const _GC<const T>& _obj) :
	type(Type::Object),
	obj(_obj.template constCast<AVM1Object>()) {}

	AVM1Value(const _GC<AVM1MovieClipRef>& _clip) :
	type(Type::MovieClip),
	clip(_clip) {}

	AVM1Value(const _GC<const AVM1MovieClipRef>& _clip) :
	AVM1Value(_clip.constCast()) {}

	~AVM1Value();
	AVM1Value& operator=(const AVM1Value& other);

	bool operator==(const AVM1Value& other) const;
	bool isInvalid() const { return type == Type::Invalid; }
	bool isValid() const { return type != Type::Invalid; }
	bool isNull() const { return type == Type::Null; }
	bool isUndefined() const { return type == Type::Undefined; }
	bool isNullOrUndefined() const { return isNull() || isUndefined(); }

	// Returns `true`, if the given value is a primitive value.
	//
	// NOTE: Boxed primitives aren't considered primitives; it's expected
	// that their `{toString,valueOf}()` handlers already had a chance
	// to unbox the contained primitive.
	bool isPrimitive() const
	{
		return type != Type::Object && type != Type::MovieClip;
	}

	// ECMA-262 2nd edition sec. 9.3. `ToNumber`.
	//
	// Flash Player diverges from the spec in sevaral ways. Which are
	// (as far as us, and other projects are aware) version gated:
	//
	// - In SWF 6, and earlier, `undefined` is converted to `0.0` (much
	// like `false`), instead of `NaN`, as required by the spec.
	// - In SWF 5, and earlier, hexadecimal isn't supported.
	// - In SWF 4, and earlier, `0.0` is returned, instead of `NaN`, if
	// a string can't be coverted to a number.
	number_t toNumber(AVM1Activation& activation, bool primitiveHint = false) const;

	// ECMA-262 2nd edition sec. 9.1. `ToPrimitive` (with `Number` hint).
	//
	// Flash Player diverges from the spec in sevaral ways. Which are
	// (as far as us, and other projects are aware) version gated:
	//
	// - `toString()` is never called when `ToPrimitive` is invoked with
	// a `Number` hint.
	// - `Object`s with uncallable `valueOf()` implementations are
	// converted to `undefined`. This isn't a special case: All values
	// are callable in AVM1.
	// - `Value`s that aren't callable `Object`s return `undefined`,
	// instead of throwing a runtime error.
	AVM1Value toPrimitiveNum(AVM1Activation& activation) const;

	// Attempts to convert a value to a primitive type.
	// All types are converted to a `Number`, except for `Date`, which
	// gets converted to a `String`.
	// If `{valueOf,toString}()` don't return a primitive, then the
	// original object is returned.
	// This is used by `ActionAdd2`, when concatenating `String`s, e.g.
	// `"a" + {}`.
	//
	// This is loosely based on the hintless version of ECMA-262 2nd
	// edition sec. 9.1. `ToPrimitive`.
	// Differences from ECMA-262:
	// - This is only used by `ActionAdd2` in AVM1, not `ActionEquals2`.
	// - `{valueOf,toString}()` are called, even if they're not functions,
	// returning `undefined`.
	// - `Date` objects won't fallback to `valueOf()`, if `toString()`
	// doesn't return primitive.
	// - `Date` objects are converted to `Number` in SWF 5.
	AVM1Value toPrimitive(AVM1Activation& activation) const;

	// ECMA-262 2nd edition sec. 11.8.5. The abstract relational
	// comparison algorithm.
	AVM1Value isLess(const AVM1Value& other, AVM1Activation& activation) const;

	// ECMA-262 2nd edition sec. 11.9.3. The abstract equality comparison
	// algorithm.
	bool isEqual(const AVM1Value& other, AVM1Activation& activation) const;

	AVM1Value isGreater(const AVM1Value& other, AVM1Activation& act) const
	{
		return other.isLess(*this, act);
	}

	bool isLessEq(const AVM1Value& other, AVM1Activation& act) const;
	AVM1Value add(AVM1Activation& act, const AVM1Value& other) const;
	template<typename T, EnableIf<_IsInt<T>::value, bool> = false>
	T toInt(AVM1Activation& act) const
	{
		using lightspark::toInt;
		return toInt<T>(toNumber(act));
	}

	uint8_t toUInt8(AVM1Activation& act) const
	{
		return toInt<uint8_t>(act);
	}

	// Convert a `Number` to a `uint16_t`, based on the ECMA-262 spec
	// for `ToUInt16`.
	// The value is truncated mod 2^16.
	// This calls `valueOf()`, and will do any necessary conversions.
	uint16_t toUInt16(AVM1Activation& act) const
	{
		return toInt<uint16_t>(act);
	}

	// Convert a `Number` to a `uint32_t`, based on the ECMA-262 spec
	// for `ToUInt32`.
	// The value is truncated mod 2^32.
	// This calls `valueOf()`, and will do any necessary conversions.
	uint32_t toUInt32(AVM1Activation& act) const
	{
		return toInt<uint32_t>(act);
	}

	int8_t toInt8(AVM1Activation& act) const
	{
		return toInt<int8_t>(act);
	}

	// Convert a `Number` to an `int16_t`, based on the ECMA-262 spec
	// for `ToInt16`.
	// The value is truncated in the range -2^15 - 2^15.
	// This calls `valueOf()`, and will do any necessary conversions.
	int16_t toInt16(AVM1Activation& act) const
	{
		return toInt<int16_t>(act);
	}

	// Convert a `Number` to an `int32_t`, based on the ECMA-262 spec
	// for `ToInt32`.
	// The value is truncated in the range -2^31 - 2^31.
	// This calls `valueOf()`, and will do any necessary conversions.
	int32_t toInt32(AVM1Activation& act) const
	{
		return toInt<int32_t>(act);
	}

	// Convert a value to a string.
	tiny_string toString(AVM1Activation& activation) const;

	// Tries to convert a value to a string.
	//
	// Returns an empty `Optional` if an error occured.
	Optional<tiny_string> tryToString(AVM1Activation& act) const try
	{
		return toString(act);
	}
	catch (...)
	{
		return {};
	}

	#ifdef USE_STRING_ID
	// Convert a value to a string ID.
	uint32_t toStringID(AVM1Activation& activation) const;
	#endif

	bool toBool(uint8_t swfVersion) const;
	tiny_string typeOf() const;
	#ifdef USE_STRING_ID
	uint32_t typeOfId() const;
	#endif

	// Convert a value to an object, if possible.
	//
	// Unlike `{tryT,t}oObject()`, this doesn't convert primitives.
	_NGC<AVM1Object> strictToObject(AVM1Activation& act) const;

	// Convert a value to an object, boxing primitives if needed.
	//
	// This can fail in 2 ways:
	// - The boxing constructor throws an exception.
	// - The value can't be converted (e.g. it's `null`, or `undefined`),
	// in which case, `NullGc` is returned.
	_NGC<AVM1Object> tryToObject(AVM1Activation& act) const;

	// Convert a value to an object, unconditionally.
	//
	// If the value can't be converted, it returns a bare object.
	_GC<AVM1Object> toObject(AVM1Activation& act) const;
	Optional<AS_BLENDMODE> toBlendMode() const;

	template<typename T>
	bool is() const
	{
		return visit(makeVisitor
		(
			[](const T&) { return true; },
			[](const auto&) { return false; }
		));
	}

	template<typename T, EnableIf<IsPrimitive<T>::value, bool> = false>
	const T* as() const
	{
		return visit(makeVisitor
		(
			[](const T& value) { return &value; },
			[](const auto&) { return nullptr; }
		));
	}

	template<typename T, EnableIf<!IsPrimitive<T>::value, bool> = false>
	_NGC<T> as() const
	{
		return visit(makeVisitor
		(
			[](const _GC<T>& value) { return _MNGC(value); },
			[](const auto&) -> _NGC<T> { return NullGc; }
		));
	}

	template<typename T, EnableIf<Conj
	<
		IsPrimitive<T>,
		Neg<_IsInt<T>>,
		Neg<IsSame<T, tiny_string>>
	>::value, bool> = false>
	Optional<T> tryAs() const
	{
		return visit(makeVisitor
		(
			[](const T& value) { return makeOptional(value); },
			[](const auto&) -> Optional<T> { return {}; }
		));
	}

	template<typename T, EnableIf<_IsInt<T>::value, bool> = false>
	Optional<T> tryAs() const
	{
		using lightspark::toInt;
		if (!is<number_t>())
			return {};
		return toInt<T>(num);
	}

	#ifndef USE_STRING_ID
	template<typename T, EnableIf<Conj
	<
		IsPrimitive<T>,
		IsSame<T, tiny_string>
	>::value, bool> = false>
	Optional<const tiny_string&> tryAs() const
	{
		if (!is<tiny_string>())
			return {};
		return makeOptionalRef(str);
	}
	#endif

	template<typename T, EnableIf<!IsPrimitive<T>::value, bool> = false>
	Optional<_GC<T>> tryAs() const
	{
		using OptGc = Optional<_GC<T>>;
		return visit(makeVisitor
		(
			[](const _GC<T>& value) { return OptGc(value); },
			[](const auto&) -> OptGc { return {}; }
		));
	}

	template<typename V>
	constexpr auto visit(V&& visitor) const
	{
		switch (type)
		{
			case Type::Undefined: return visitor(UndefinedVal {}); break;
			case Type::Null: return visitor(NullVal {}); break;
			case Type::Bool: return visitor(_bool); break;
			case Type::Number: return visitor(num); break;
			case Type::String: return visitor(str); break;
			case Type::Object: return visitor(obj); break;
			case Type::MovieClip: return visitor(clip); break;
			default: assert(false); break;
		}
		return decltype(visitor(UndefinedVal {}))();
	}

	static AVM1Value undefinedVal;
	static AVM1Value nullVal;
};

template<>
bool AVM1Value::is<tiny_string>() const
{
	return type == Type::String;
}

template<>
bool AVM1Value::is<AVM1MovieClip>() const
{
	return type == Type::MovieClip;
}

template<>
bool AVM1Value::is<MovieClip>() const
{
	return type == Type::MovieClip;
}

template<>
bool AVM1Value::is<AVM1Null>() const
{
	return type == Type::Null;
}

template<>
bool AVM1Value::is<AVM1Object>() const
{
	return type == Type::Object;
}

template<>
bool AVM1Value::is<AVM1String>() const
{
	return type == Type::String;
}

template<>
bool AVM1Value::is<AVM1Undefined>() const
{
	return type == Type::Undefined;
}

std::ostream& operator<<(std::ostream& s, const AVM1Value& val);
std::ostream& operator<<(std::ostream& s, const UndefinedVal&);
std::ostream& operator<<(std::ostream& s, const NullVal&);

// Converts a `tiny_string` to a `number_t`
//
// This function might fail on some invalid inputs, in which case, `NaN`
// is returned.
//
// `isStrict` usually indicates whether to act like `Number()`, or
// `parseFloat()`.
// - `isStrict == true` fails on trailing garbage (like `Number()`).
// - `isStrict == false` ignores trailing garbage (like `parseFloat()`).
number_t parseFloatImpl(const tiny_string& str, bool isStrict);

}
#endif /* SCRIPTING_AVM1_VALUE_H */
