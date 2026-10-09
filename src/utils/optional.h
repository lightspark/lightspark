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

template<typename T, typename = void>
class OptionalStorage;

template<typename T>
using IsOptional = IsSpecializationOf<T, OptionalStorage>;

struct BadOptionalAccess : public std::logic_error
{
	BadOptionalAccess() : std::logic_error("BadOptionalAccess exception") {}
	virtual ~BadOptionalAccess() noexcept {}
};

template<typename T>
class OptionalStorage<T, EnableIf<!HasTrivialDtor<T>::value>>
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

	constexpr T&& getValue() &&
	{
		if (!exists)
			throw BadOptionalAccess();
		return std::move(reinterpret_cast<T&>(data));
	}

	constexpr const T&& getValue() const&&
	{
		if (!exists)
			throw BadOptionalAccess();
		return std::move(reinterpret_cast<const T&>(data));
	}
};

template<typename T>
class OptionalStorage<T, EnableIf<HasTrivialDtor<T>::value>>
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

	constexpr T&& getValue() &&
	{
		if (!exists)
			throw BadOptionalAccess();
		return std::move(reinterpret_cast<T&>(data));
	}

	constexpr const T&& getValue() const&&
	{
		if (!exists)
			throw BadOptionalAccess();
		return std::move(reinterpret_cast<const T&>(data));
	}
};

// Based on `optional<T&>` from https://github.com/TartanLlama/optional
template<typename T>
class OptionalStorage<T&, void>
{
private:
	template<typename U>
	using IsOptStorage = IsSpecializationOf<Decay<U>, OptionalStorage>;

	T* data;
protected:
	template<typename U = T, EnableIf<!isOptStorage<U>::value, bool> = false>
	void constructValue(U&& value)
	{
		static_assert(std::is_lvalue_reference<U>::value, "U must be an lvalue");
		data = std::addressof(value);
	}
public:
	using ValueType = T;

	constexpr OptionalStorage() noexcept : data(nullptr) {}
	template<typename U = T, EnableIf<!isOptStorage<U>::value, bool> = false>
	constexpr OptionalStorage(U&& value) noexcept : data(std::addressof(value))
	{
		static_assert(std::is_lvalue_reference<U>::value, "U must be an lvalue");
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

	constexpr T&& getValue() &&
	{
		if (data == nullptr)
			throw BadOptionalAccess();
		return std::move(*data);
	}

	constexpr const T&& getValue() const&&
	{
		if (data == nullptr)
			throw BadOptionalAccess();
		return std::move(*data);
	}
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
public:
	constexpr Optional() noexcept {}
	constexpr Optional(NullOpt) noexcept {}
	constexpr Optional(const T& value) : Base(value) {}
	constexpr Optional(T&& value) noexcept
	(
		HasNothrowCtor<T>::value
	) : Base(std::move(value)) {}

	Optional(const Optional& other) : Base()
	{
		if (other.hasValue())
			constructValue(*other);
	}

	Optional(Optional&& other) : Base()
	{
		if (other.hasValue())
			constructValue(std::move(*other));
	}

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

	template<typename U = T, EnableIf<
	(
		HasCtor<T, U&&>::value &&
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
		std::is_nothrow_move_assignable<T>::value &&
		HasNothrowMoveCtor<T>::value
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

	template<typename U, EnableIf<IsSame<Decay<U>, T>::value, bool> = false>
	Optional& operator=(U&& value)
	{
		if (hasValue())
			getValue() = std::forward<U>(value);
		else
			constructValue(std::forward<U>(value));
		return *this;
	}

	T releaseValue()
	{
		if (!hasValue())
			throw BadOptionalAccess();
		T releasedValue = std::move(getValue());
		clear();
		return releasedValue;
	}

	T* operator->() { return &getValue(); }
	T* operator->() const { return &getValue(); }
	T& operator*() & { return getValue(); }
	const T& operator*() const& { return getValue(); }
	T&& operator*() && { return getValue(); }
	const T&& operator*() const&& { return getValue(); }
	constexpr Optional<T&> asRef()
	{
		if (hasValue())
			return Optional<T&>(getValue());
		return Optional<T&>(nullOpt);
	}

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
		std::is_nothrow_move_constructible<T>::value &&
		IsNothrowSwappable<T>::value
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
