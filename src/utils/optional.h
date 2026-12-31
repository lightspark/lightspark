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

#ifndef UTILS_OPTIONAL_H
#define UTILS_OPTIONAL_H 1

#include <stdexcept>
#include <cstdint>

#include "utils/type_traits.h"
#include "utils/utility.h"

namespace lightspark
{

template<typename T>
class Optional;

template<typename T>
using IsOptional = IsSpecializationOf<T, Optional>;

struct BadOptionalAccess : public std::logic_error
{
	BadOptionalAccess() : std::logic_error("BadOptionalAccess exception") {}
	virtual ~BadOptionalAccess() noexcept {}
};

template<typename T, typename = void>
class OptionalStorage;

template<typename T>
class OptionalStorage<T, EnableIf
<
	!IsRef<T>::value &&
	!HasTrivialDtor<T>::value
>>
{
private:
	alignas(T) uint8_t data[sizeof(T)];
	bool exists { false };
protected:
	template<typename... Args>
	void constructValue(Args&&... args)
	{
		new (&data) T(std::forward<Args>(args)...);
		exists = true;
	}

	constexpr T&& getRValueRef()
	{
		if (!exists)
			throw BadOptionalAccess();
		return std::move(reinterpret_cast<T&>(data));
	}
public:
	using ValueType = T;

	constexpr OptionalStorage() noexcept = default;
	OptionalStorage(const T& value) : exists(true)
	{
		new (&data) T(value);
	}

	OptionalStorage(T&& value) : exists(true)
	{
		new (&data) T(std::move(value));
	}

	template<typename... Args>
	OptionalStorage(InPlaceTag, Args&&... args) : exists(true)
	{
		new (&data) T { std::forward<Args>(args)... };
	}

	template<typename U, typename... Args, EnableIf<HasCtor
	<
		T,
		std::initializer_list<U>&,
		Args&&...
	>::value, bool> = false>
	OptionalStorage(InPlaceTag, std::initializer_list<U> list, Args&&... args) : exists(true)
	{
		new (&data) T { list, std::forward<Args>(args)... };
	}

	OptionalStorage(const OptionalStorage& other) : exists(other.exists)
	{
		if (exists)
			new (&data) T(other.getValue());
	}

	OptionalStorage(OptionalStorage&& other) : exists(other.exists)
	{
		if (exists)
			new (&data) T(std::move(other.getValue()));
	}

	~OptionalStorage() { clear(); }
	void clear()
	{
		if (!exists)
			return;
		reinterpret_cast<T&>(data).~T();
		exists = false;
	}

	constexpr explicit operator bool() const { return exists; }
	constexpr bool hasValue() const noexcept { return exists; }
	constexpr T& getValue() &
	{
		if (!exists)
			throw BadOptionalAccess();
		return reinterpret_cast<T&>(data);
	}

	constexpr const T& getValue() const&
	{
		if (!exists)
			throw BadOptionalAccess();
		return reinterpret_cast<const T&>(data);
	}

	constexpr T&& getValue() && { return getRValueRef(); }
	constexpr const T&& getValue() const&& { return getRValueRef(); }
};

template<typename T>
class OptionalStorage<T, EnableIf
<
	!IsRef<T>::value &&
	HasTrivialDtor<T>::value
>>
{
private:
	alignas(T) uint8_t data[sizeof(T)];
	bool exists { false };
protected:
	template<typename... Args>
	void constructValue(Args&&... args)
	{
		new (&data) T(std::forward<Args>(args)...);
		exists = true;
	}

	constexpr T&& getRValueRef()
	{
		if (!exists)
			throw BadOptionalAccess();
		return std::move(reinterpret_cast<T&>(data));
	}
public:
	using ValueType = T;

	OptionalStorage() noexcept = default;
	OptionalStorage(const T& value) : exists(true)
	{
		new (&data) T(value);
	}

	OptionalStorage(T&& value) : exists(true)
	{
		new (&data) T(std::move(value));
	}

	template<typename... Args>
	OptionalStorage(InPlaceTag, Args&&... args) : exists(true)
	{
		new (&data) T { std::forward<Args>(args)... };
	}

	template<typename U, typename... Args, EnableIf<HasCtor
	<
		T,
		std::initializer_list<U>&,
		Args&&...
	>::value, bool> = false>
	OptionalStorage
	(
		InPlaceTag,
		std::initializer_list<U> list,
		Args&&... args
	) : exists(true)
	{
		new (&data) T { list, std::forward<Args>(args)... };
	}

	OptionalStorage(const OptionalStorage& other) : exists(other.exists)
	{
		if (exists)
			new (&data) T(other.getValue());
	}

	OptionalStorage(OptionalStorage&& other) : exists(other.exists)
	{
		if (exists)
			new (&data) T(std::move(other.getValue()));
	}

	~OptionalStorage() = default;
	void clear() { exists = false; }
	constexpr explicit operator bool() const { return exists; }
	constexpr bool hasValue() const noexcept { return exists; }
	constexpr T& getValue() &
	{
		if (!exists)
			throw BadOptionalAccess();
		return reinterpret_cast<T&>(data);
	}

	constexpr const T& getValue() const&
	{
		if (!exists)
			throw BadOptionalAccess();
		return reinterpret_cast<const T&>(data);
	}

	constexpr T&& getValue() && { return getRValueRef(); }
	constexpr const T&& getValue() const&& { return getRValueRef(); }
};

// Based on `optional<T&>` from https://github.com/TartanLlama/optional
template<typename T>
class OptionalStorage<T&, void>
{
private:
	using Self = OptionalStorage;
	template<typename U>
	using IsOptStorage = IsSpecializationOf<Decay<U>, OptionalStorage>;

	T* data;
protected:
	template<typename U = T, EnableIf<!IsOptStorage<U>::value, bool> = false>
	void constructValue(U&& value)
	{
		static_assert(IsLValRef<U>::value, "U must be an lvalue");
		data = std::addressof(value);
	}

	constexpr T&& getRValueRef()
	{
		if (data == nullptr)
			throw BadOptionalAccess();
		return std::move(*data);
	}
public:
	using ValueType = T;

	constexpr OptionalStorage() noexcept : data(nullptr) {}
	constexpr OptionalStorage(const Self& other) noexcept = default;
	constexpr OptionalStorage(Self&& other) = default;
	template<typename U = T, EnableIf
	<(
		!IsOptStorage<U>::value &&
		!std::is_const<RemoveRef<U>>::value
	), bool> = false>
	constexpr OptionalStorage(U&& value) noexcept :
	data(std::addressof(value))
	{
		static_assert(IsLValRef<U>::value, "U must be an lvalue");
	}

	template<typename U = T, EnableIf
	<(
		!IsOptStorage<U>::value &&
		std::is_const<RemoveRef<U>>::value
	), bool> = false>
	constexpr OptionalStorage(U&& value) noexcept :
	data(const_cast<RemoveCVRef<U>*>(std::addressof(value)))
	{
		static_assert(IsLValRef<U>::value, "U must be an lvalue");
	}

	~OptionalStorage() = default;

	void clear() noexcept { data = nullptr; }
	constexpr bool hasValue() const noexcept { return data != nullptr; }
	constexpr T& getValue() &
	{
		if (data == nullptr)
			throw BadOptionalAccess();
		return *data;
	}

	constexpr const T& getValue() const&
	{
		if (data == nullptr)
			throw BadOptionalAccess();
		return *data;
	}

	constexpr T&& getValue() && { return getRValueRef(); }
	constexpr const T&& getValue() const&& { return getRValueRef(); }
};

struct NullOpt
{
	constexpr explicit NullOpt() = default;
};

static constexpr NullOpt nullOpt {};

// Based on `optional` from EASTL.
template<typename T>
class Optional : public OptionalStorage<T>
{
	using Base = OptionalStorage<T>;

	#define NO_OPT_LHS(trait, type) \
	Neg<trait<type, Optional<U>&>>, \
	Neg<trait<type, Optional<U>&&>>, \
	Neg<trait<type, const Optional<U>&>>, \
	Neg<trait<type, const Optional<U>&&>>

	#define NO_OPT_RHS(trait, type) \
	Neg<trait<Optional<U>&, type>>, \
	Neg<trait<Optional<U>&&, type>>, \
	Neg<trait<const Optional<U>&, type>>, \
	Neg<trait<const Optional<U>&&, type>>

	template<typename U>
	using CanAssign = Conj
	<
		HasCtor<T, const RemoveCVRef<U>&>,
		HasAssign<T&, const RemoveCVRef<U>&>,
		NO_OPT_LHS(HasCtor, T),
		NO_OPT_RHS(std::is_convertible, T),
		NO_OPT_LHS(HasAssign, T&)
	>;

	#undef NO_OPT_RHS
	#undef NO_OPT_LHS
public:
	using typename Base::ValueType;
	using Base::constructValue;
	using Base::clear;
	using Base::hasValue;
	using Base::getValue;
	using Base::getRValueRef;

	constexpr Optional() noexcept {}
	Optional(const Optional& other) = default;
	constexpr Optional(NullOpt) noexcept {}
	constexpr Optional(const ValueType& value) : Base(value) {}
	constexpr Optional(ValueType&& value) noexcept
	(
		HasNothrowCtor<ValueType>::value
	) : Base(std::move(value)) {}

	template<typename... Args, EnableIf<HasCtor
	<
		Base,
		Args&&...
	>::value, bool> = false>
	constexpr explicit Optional
	(
		InPlaceTag tag,
		Args&&... args
	) : Base(tag, std::forward<Args>(args)...) {}

	template<typename U, typename... Args, EnableIf<HasCtor
	<
		Base,
		std::initializer_list<U>&,
		Args&&...
	>::value, bool> = false>
	explicit Optional
	(
		InPlaceTag tag,
		std::initializer_list<U> list,
		Args&&... args
	) : Base(tag, list, std::forward<Args>(args)...) {}

	template<typename U = ValueType, EnableIf<
	(
		HasCtor<ValueType, U&&>::value &&
		!IsSame<RemoveCVRef<U>, InPlaceTag>::value &&
		!IsSame<RemoveCVRef<U>, Optional>::value
	), bool> = false>
	explicit constexpr Optional(InPlaceTag tag, U&& value) : Base
	(
		tag,
		std::forward<U>(value)
	) {}

	Optional& operator=(NullOpt)
	{
		reset();
		return *this;
	}

	Optional& operator=(const Optional& other)
	{
		if (!hasValue() && !other.hasValue())
			return *this;
		if (hasValue() == other.hasValue())
			getValue() = other.getValue();
		else if (hasValue())
			clear();
		else
			constructValue(other.getValue());
		return *this;
	}

	Optional& operator=(Optional&& other) noexcept(noexcept
	(
		HasNothrowMoveAssign<ValueType>::value &&
		HasNothrowMoveCtor<ValueType>::value
	))
	{
		if (!hasValue() && !other.hasValue())
			return *this;
		if (hasValue() == other.hasValue())
			getValue() = std::move(other.getValue());
		else if (hasValue())
			clear();
		else
			constructValue(std::move(other.getValue()));
		return *this;
	}

	template<typename U, EnableIf<CanAssign<U>::value, bool> = false>
	Optional& operator=(const Optional<U>& other)
	{
		if (!hasValue() && !other.hasValue())
			return *this;
		if (hasValue() == other.hasValue())
			getValue() = other.getValue();
		else if (hasValue())
			clear();
		else
			constructValue(other.getValue());
		return *this;
	}

	template<typename U, EnableIf<IsSame<Decay<U>, ValueType>::value, bool> = false>
	Optional& operator=(U&& value)
	{
		if (hasValue())
			getValue() = std::forward<U>(value);
		else
			constructValue(std::forward<U>(value));
		return *this;
	}

	ValueType releaseValue()
	{
		if (!hasValue())
			throw BadOptionalAccess();
		T releasedValue = std::move(getValue());
		clear();
		return releasedValue;
	}

	ValueType* operator->() { return &getValue(); }
	ValueType* operator->() const { return &getValue(); }
	ValueType& operator*() & { return getValue(); }
	const ValueType& operator*() const& { return getValue(); }
	ValueType&& operator*() && { return getRValueRef(); }
	const ValueType&& operator*() const&& { return getRValueRef(); }
	template<typename U = T, EnableIf<!IsRef<U>::value, bool> = false>
	constexpr Optional<T&> asRef()
	{
		if (hasValue())
			return Optional<T&>(getValue());
		return Optional<T&>(nullOpt);
	}

	template<typename U = T, EnableIf<!IsRef<U>::value, bool> = false>
	constexpr Optional<const T&> asRef() const
	{
		if (hasValue())
			return Optional<const T&>(getValue());
		return Optional<const T&>(nullOpt);
	}

	template<typename U>
	T valueOr(U&& _default) const
	{
		return hasValue() ? getValue() : static_cast<T>(std::forward<U>(_default));
	}

	template<typename U>
	T valueOr(U&& _default)
	{
		return hasValue() ? getValue() : static_cast<T>(std::forward<U>(_default));
	}

	template<typename F>
	constexpr Optional filter(const F&& func) const
	{
		return hasValue() && func(getValue()) ? *this : nullOpt;
	}

	constexpr Optional filter(bool flag) const
	{
		return hasValue() && flag ? *this : nullOpt;
	}

	template<typename F>
	constexpr auto andThen(const F&& func) const
	{
		using Result = decltype(func(getValue()));
		static_assert(IsOptional<Result>::value, "F must return an `Optional`");
		return hasValue() ? func(getValue()) : Result(nullOpt);
	}

	template<typename F>
	constexpr auto transform(const F&& func) const
	{
		using Result = decltype(func(getValue()));
		return hasValue() ? func(getValue()) : Result(nullOpt);
	}

	template<typename F, typename U>
	constexpr U transformOr(const U& _default, const F&& func) const
	{
		return hasValue() ? func(getValue()) : _default;
	}

	template<typename F>
	constexpr Optional<T> orElse(const F&& func) const { return hasValue() ? *this : func(); }

	template<typename Pred, typename F>
	constexpr Optional orElseIf(const Pred&& pred, const F&& func) const
	{
		return hasValue() ? *this : (pred() ? Optional<T>(func()) : nullOpt);
	}

	template<typename F>
	constexpr Optional orElseIf(bool flag, const F&& func) const
	{
		return hasValue() ? *this : (flag ? Optional<T>(func()) : nullOpt);
	}

	template<typename... Args, EnableIf<HasCtor
	<
		Base,
		Args&&...
	>::value, bool> = false>
	void emplace(Args&&... args)
	{
		if (hasValue())
			clear();
		constructValue(std::forward<Args>(args)...);
	}

	template<typename U, typename... Args, EnableIf<HasCtor
	<
		Base,
		std::initializer_list<U>&,
		Args&&...
	>::value, bool> = false>
	void emplace(std::initializer_list<U> list, Args&&... args)
	{
		if (hasValue())
			clear();
		constructValue(list, std::forward<Args>(args)...);
	}

	void swap(Optional& other) noexcept
	(
		HasNothrowMoveCtor<ValueType>::value &&
		IsNothrowSwappable<ValueType>::value
	)
	{
		if (!hasValue() && !other.hasValue())
			return;
		if (hasValue() == other.hasValue())
		{
			std::swap(**this, *other);
			return;
		}

		auto& a = hasValue() ? *this : other;
		auto& b = hasValue() ? other : *this;
		b.constructValue(std::move(*a));
		a.clear();
	}

	void reset()
	{
		if (hasValue())
			clear();
	}

	constexpr explicit operator bool() const noexcept { return hasValue(); }
	template<typename U>
	constexpr bool operator==(const Optional<U>& other) const
	{
		return hasValue() == other.hasValue() &&
		(
			!hasValue() ||
			getValue() == other.getValue()
		);
	}

	template<typename U>
	constexpr bool operator<(const Optional<U>& other) const
	{
		return other.hasValue() &&
		(
			!hasValue() ||
			getValue() < other.getValue()
		);
	}

	template<typename U>
	constexpr bool operator==(const U& other) const
	{
		return hasValue() && getValue() == other;
	}

	template<typename U>
	constexpr bool operator<(const U& other) const
	{
		return hasValue() && getValue() < other;
	}

	template<typename U>
	constexpr bool operator!=(const U& other) const
	{
		return !(*this == other);
	}

	template<typename U>
	constexpr bool operator<=(const U& other) const
	{
		return !(other < *this);
	}

	template<typename U>
	constexpr bool operator>(const U& other) const
	{
		return other < *this;
	}

	template<typename U>
	constexpr bool operator>=(const U& other) const
	{
		return !(*this < other);
	}

	// NOTE: These are here for code compatibility with `std::optional`.
	constexpr bool has_value() const noexcept { return hasValue(); }
	T& value() & { return getValue(); }
	const T& value() const& { return getValue(); }
	T&& value() && { return getValue(); }
	const T&& value() const&& { return getValue(); }
	template<typename U>
	T value_or(U&& _default) const { return valueOr(_default); }
	template<typename U>
	T value_or(U&& _default) { return valueOr(_default); }
	template<typename F>
	constexpr auto and_then(const F&& func) const { return andThen(func); }
	template<typename F>
	constexpr Optional or_else(const F&& func) const { return orElse(func); }
};

template<typename T>
constexpr Optional<Decay<T>> makeOptional(T&& value)
{
	return Optional<Decay<T>>(std::forward<T>(value));
}

template<typename T, typename... Args>
constexpr Optional<T> makeOptional(Args&&... args)
{
	return Optional<T>(InPlaceTag {}, std::forward<Args>(args)...);
}

template<typename T, typename U, typename... Args>
constexpr Optional<T> makeOptional(const std::initializer_list<U>& list, Args&&... args)
{
	return Optional<T>(InPlaceTag {}, list, std::forward<Args>(args)...);
}

template<typename T>
constexpr Optional<T&> makeOptionalRef(T& value)
{
	return Optional<T&>(value);
}

};
#endif /* UTILS_OPTIONAL_H */
