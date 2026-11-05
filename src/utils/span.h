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

#ifndef UTILS_SPAN_H
#define UTILS_SPAN_H 1

#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>

#include "utils/type_traits.h"
#include "utils/utility.h"

// Based on `tcb::span` from https://github.com/tcbrindle/span
namespace lightspark
{

constexpr size_t dynExtent = SIZE_MAX;

template<typename T, size_t N = dynExtent>
class Span;

namespace Detail
{

template<typename T, size_t N>
class SpanStorage
{
private:
	T* data;
	static constexpr size_t size = N;
public:
	template<EnableIf<!std::is_const<T>::value, bool> = false>
	constexpr SpanStorage
	(
		T* _data = nullptr,
		size_t _size = 0
	) noexcept : data(_data) {}

	constexpr SpanStorage
	(
		const T* _data = nullptr,
		size_t _size = 0
	) noexcept : data(const_cast<T*>(_data)) {}

	constexpr T* getData() const { return data; }
	constexpr T* getData() { return data; }
	constexpr size_t getSize() const { return size; }
};

template<typename T>
class SpanStorage<T, dynExtent>
{
private:
	T* data;
	size_t size;
public:
	constexpr SpanStorage
	(
		T* _data = nullptr,
		size_t _size = 0
	) noexcept : data(_data), size(_size) {}

	constexpr T* getData() const { return data; }
	constexpr T* getData() { return data; }
	constexpr size_t getSize() const { return size; }
};

// Implementation of C++17's `std::{size,data}()`.
template<typename T>
constexpr auto size(const T& cont) -> decltype(cont.size())
{
	return cont.size();
}

template<typename T, size_t N>
constexpr size_t size(const T(&array)[N])
{
	return N;
}

template<typename T>
constexpr auto data(const T& cont) -> decltype(cont.data())
{
	return cont.data();
}

template<typename T>
constexpr auto data(T& cont) -> decltype(cont.data())
{
	return cont.data();
}

template<typename T, size_t N>
constexpr T* data(T(&array)[N])
{
	return array;
}

template<typename T>
constexpr const T* data(const std::initializer_list<T>& list)
{
	return list.begin();
}

template<typename T>
struct IsSpan : std::false_type {};
template<typename T, size_t N>
struct IsSpan<Span<T, N>> : std::true_type {};
template<typename T>
struct IsStdArray : std::false_type {};
template<typename T, size_t N>
struct IsStdArray<std::array<T, N>> : std::true_type {};
template<typename T>
using DataT = decltype(Detail::data(std::declval<T>()));
template<typename T>
using SizeT = decltype(Detail::size(std::declval<T>()));

template<typename, typename = void>
struct HasSizeAndData : std::false_type {};
template<typename T>
struct HasSizeAndData<T, VoidT<SizeT<T>, DataT<T>>> : std::true_type {};

template<typename T, typename U = RemoveCVRef<T>>
struct IsContainer : Conj
<
	Neg<IsSpan<U>>,
	Neg<IsStdArray<U>>,
	Neg<IsArray<U>>,
	HasSizeAndData<T>
> {};

template<typename T, typename E, typename = void>
struct IsValidElemType : std::false_type {};

template<typename T, typename E>
struct IsValidElemType<T, E, EnableIf
<
	!IsSame<RemoveCV<DataT<T>>, void>::value &&
	std::is_convertible<RemovePtr<DataT<T>> (*)[], E (*)[]>::value
>> : std::true_type {};

template<typename, typename = size_t>
struct IsComplete : std::false_type {};
template<typename T>
struct IsComplete<T, decltype(sizeof(T))> : std::true_type {};

};

template<typename T, size_t N>
class Span
{
public:
	using ElemType = T;
	using ValueType = RemoveCV<T>;
	using SizeType = size_t;
	using DiffType = ptrdiff_t;
	using Ptr = T*;
	using ConstPtr = const T*;
	using Ref = T&;
	using ConstRef = const T&;
	using Iter = Ptr;
	using RevIter = std::reverse_iterator<Iter>;

	template<typename U>
	using AsSpan = Span<CVOf<T, U>,
	(
		N != dynExtent ?
		(N * sizeof(T)) / sizeof(U) :
		dynExtent
	)>;

	using ByteSpan = AsSpan<uint8_t>;
private:
	static_assert
	(
		std::is_object<T>::value,
		"`Span`'s element type must be an object type "
		"(not a reference, or `void`)."
	);

	static_assert
	(
		Detail::IsComplete<T>::value,
		"`Span`'s element type must be a complete type "
		"(not a forward declaration)."
	);

	static_assert
	(
		!std::is_abstract<T>::value,
		"`Span`'s element type can't be an abstract class."
	);

	using StorageType = Detail::SpanStorage<T, N>;
	StorageType storage;
	#define EXPECT(exceptionType, expr) \
		if (!(expr)) \
			throw exceptionType("Expected: `" #expr "`.")

	template<size_t... Is>
	constexpr ElemType atLEImpl(SizeType idx, std::index_sequence<Is...>) const
	{
		static_assert
		(
			sizeof...(Is) == sizeof(ElemType),
			"Span::atLEImpl(): Index sequence size must be "
			"the same size as `ElemType`."
		);

		ValueType ret(0);
		auto bytes = subSpan(idx, 1).asBytes();
		auto it = bytes.begin();

		// Perform the little endian read by shifting in bytes to the
		// left, which is both portable, and efficient.
		(void)std::initializer_list<int> { (ret |= ValueType(*it++) << (Is * CHAR_BIT), 0)... };
		return ret;
	}

	template<size_t... Is>
	constexpr ElemType atBEImpl(SizeType idx, std::index_sequence<Is...>) const
	{
		static_assert
		(
			sizeof...(Is) == sizeof(ElemType),
			"Span::atBEImpl(): Index sequence size must be "
			"the same size as `ElemType`."
		);

		ValueType ret(0);
		auto bytes = subSpan(idx, 1).asBytes();
		auto it = bytes.rbegin();

		// Perform the big endian read by shifting in bytes to the left,
		// which is both portable, and efficient.
		(void)std::initializer_list<int> { (ret |= ValueType(*it++) << (Is * CHAR_BIT), 0)... };
		return ret;
	}
public:
	// STL compatible type names.
	using element_type = ElemType;
	using value_type = ValueType;
	using size_type = SizeType;
	using difference_type = DiffType;
	using pointer = Ptr;
	using const_pointer = ConstPtr;
	using reference = Ref;
	using const_reference = ConstRef;
	using iterator = Iter;
	using reverse_iterator = RevIter;

	static constexpr SizeType extent = N;

	template<size_t M = N, EnableIf<
	(
		M == dynExtent ||
		M <= 0
	), bool> = false>
	constexpr Span() noexcept {}

	constexpr Span(Iter data, SizeType size) : storage(data, size)
	{
		EXPECT(std::length_error,
		(
			N == dynExtent ||
			size == N
		));
	}

	constexpr Span(Iter first, Iter last) : storage(first, last - first)
	{
		EXPECT(std::length_error,
		(
			N == dynExtent ||
			(last - first) == static_cast<ptrdiff_t>(N)
		));
	}

	template<size_t M, size_t E = N, EnableIf<
	(
		(E == dynExtent || M == E) &&
		!std::is_const<T>::value &&
		Detail::IsValidElemType<T (&)[M], T>::value
	), bool> = false>
	constexpr Span(T (&array)[M]) noexcept : storage(array, M) {}

	template<size_t M, size_t E = N, EnableIf<
	(
		(E == dynExtent || M == E) &&
		Detail::IsValidElemType<const T (&)[M], const T>::value
	), bool> = false>
	constexpr Span(const T (&array)[M]) noexcept : storage(array, M) {}

	template<size_t M, size_t E = N, EnableIf<
	(
		(E == dynExtent || M == E) &&
		Detail::IsValidElemType<std::array<T, M>, T>::value
	), bool> = false>
	constexpr Span
	(
		std::array<T, M>& array
	) noexcept : storage(array.data(), M) {}

	template<size_t M, size_t E = N, EnableIf<
	(
		(E == dynExtent || M == E) &&
		Detail::IsValidElemType<const std::array<T, M>, T>::value
	), bool> = false>
	constexpr Span
	(
		const std::array<T, M>& array
	) noexcept : storage(array.data(), M) {}

	template<typename U, size_t E = N, EnableIf<
	(
		E == dynExtent &&
		Detail::IsContainer<U>::value &&
		Detail::IsValidElemType<U&, ElemType>::value
	), bool> = false>
	constexpr Span(U& cont) : storage
	(
		Detail::data(cont),
		Detail::size(cont)
	) {}

	template<typename U, size_t E = N, EnableIf<
	(
		E == dynExtent &&
		Detail::IsContainer<U>::value &&
		Detail::IsValidElemType<const U&, ElemType>::value
	), bool> = false>
	constexpr Span(const U& cont) : storage
	(
		Detail::data(cont),
		Detail::size(cont)
	) {}

	constexpr Span(const Span& other) noexcept = default;

	template<typename U, size_t M, EnableIf<
	(
		(N == dynExtent || M == dynExtent || N == M) &&
		std::is_convertible<U (*)[], T (*)[]>::value
	), bool> = false>
	constexpr Span(const Span<U, M>& other) : storage
	(
		other.getData(),
		other.getSize()
	) {}

	~Span() noexcept = default;

	constexpr Span& operator=(const Span& other) noexcept = default;

	template<size_t M>
	constexpr Span<T, M> getFirst() const
	{
		EXPECT(std::range_error, M <= getSize());
		return { getData(), M };
	}

	template<size_t M>
	constexpr Span<T, M> getLast() const
	{
		EXPECT(std::range_error, M <= getSize());
		return { getData() + (getSize() - M), M };
	}

	template<size_t offset, size_t M = dynExtent>
	constexpr auto subSpan() const
	{
		EXPECT(std::range_error, offset <= getSize() &&
		(
			M == dynExtent ||
			(offset + M) <= getSize()
		));
		return
		{
			getData() + offset,
			M != dynExtent ? M : getSize() - offset
		};
	}

	template<size_t M>
	constexpr Span<T, M> tryGetFirst() const
	{
		return { getData(), M <= getSize() ? M : 0 };
	}

	template<size_t M>
	constexpr Span<T, M> tryGetLast() const
	{
		if (M > getSize())
			return { getData(), SizeType(0) };
		return { getData() + (getSize() - M), M };
	}

	template<size_t offset, size_t M = dynExtent>
	constexpr auto trySubSpan() const
	{
		bool inRange = offset <= getSize() &&
		(
			M == dynExtent ||
			(offset + M) <= getSize()
		);

		if (!inRange)
			return { getData(), SizeType(0) };
		return
		{
			getData() + offset,
			M != dynExtent ? M : getSize() - offset
		};
	}

	constexpr Span<T, dynExtent> getFirst(SizeType size) const
	{
		EXPECT(std::range_error, size <= getSize());
		return { getData(), size };
	}

	constexpr Span<T, dynExtent> getLast(SizeType size) const
	{
		EXPECT(std::range_error, size <= getSize());
		return { getData() + (getSize() - size), size };
	}

	constexpr Span<T, dynExtent> subSpan
	(
		SizeType offset,
		SizeType size = dynExtent
	) const
	{
		EXPECT(std::range_error, offset <= getSize() &&
		(
			size == dynExtent ||
			(offset + size) <= getSize()
		));
		return
		{
			getData() + offset,
			size != dynExtent ? size : getSize() - offset
		};
	}

	constexpr Span<T, dynExtent> tryGetFirst(SizeType size) const
	{
		return { getData(), size <= getSize() ? size : 0 };
	}

	constexpr Span<T, dynExtent> tryGetLast(SizeType size) const
	{
		if (size > getSize())
			return { getData(), SizeType(0) };
		return { getData() + (getSize() - size), size };
	}

	constexpr Span<T, dynExtent> trySubSpan
	(
		SizeType offset,
		SizeType size = dynExtent
	) const
	{
		bool inRange = offset <= getSize() &&
		(
			size == dynExtent ||
			(offset + size) <= getSize()
		);

		if (!inRange)
			return { getData(), SizeType(0) };
		return
		{
			getData() + offset,
			size != dynExtent ? size : getSize() - offset
		};
	}

	constexpr SizeType getSize() const noexcept
	{
		return storage.getSize();
	}

	constexpr SizeType size() const noexcept { return getSize(); }
	template<typename U>
	constexpr SizeType getSizeAs() const noexcept
	{
		return getByteSize() / sizeof(U);
	}

	constexpr SizeType getByteSize() const noexcept
	{
		return getSize() * sizeof(T);
	}

	constexpr bool empty() const noexcept { return getSize() == 0; }

	constexpr Ref at(SizeType i) const
	{
		if (i >= getSize())
			throw std::out_of_range("Span::at(): `i >= getSize()`");
		return getData()[i];
	}

	// Returns a reference of type `U` to an element at the specified
	// index.
	//
	// NOTE: The index read is in terms of `T`, not `U`, which means it
	// might perform an unaligned `U` read.
	template<typename U, EnableIf<std::is_convertible
	<
		U,
		ValueType
	>::value, bool> = false>
	constexpr CVOf<T, U>& atAs(SizeType i) const
	{
		auto byteIdx = i * sizeof(T);
		if ((byteIdx / sizeof(U)) >= getSizeAs<U>())
			throw std::out_of_range("Span::atAs(): `i >= getSizeAs<U>()`");
		constexpr auto size = std::max<SizeType>
		(
			sizeof(U) / sizeof(T),
			1
		);
		return subSpan(i, size).template as<U>().front();
	}

	// Performs a little endian read of type `U` at the specified index.
	//
	// NOTE: The index read is in terms of `T`, not `U`, but shouldn't
	// perform an unaligned read, due to reading it out as bytes.
	template<typename U, EnableIf<IsInt<U>::value, bool> = false>
	constexpr CVOf<T, U> atLE(SizeType idx) const
	{
		auto byteIdx = idx * sizeof(T);
		if ((byteIdx / sizeof(U)) >= getSizeAs<U>())
			throw std::out_of_range("Span::atLE<U>(): `idx >= getSizeAs<U>()`");
		constexpr auto size = std::max<SizeType>
		(
			sizeof(U) / sizeof(T),
			1
		);
		return subSpan(idx, size).template as<U>().atLE(0);
	}

	template<typename U, EnableIf<IsSame<RemoveCV<U>, float>::value, bool> = false>
	constexpr float atLE(SizeType idx) const
	{
		union
		{
			uint32_t from;
			float to;
		} ret;
		ret.from = atLE<uint32_t>(idx);
		return ret.to;
	}

	template<typename U, EnableIf<IsSame<RemoveCV<U>, double>::value, bool> = false>
	constexpr double atLE(SizeType idx) const
	{
		union
		{
			uint64_t from;
			double to;
		} ret;
		ret.from = atLE<uint64_t>(idx);
		return ret.to;
	}

	// Performs a little endian read at the specified index.
	constexpr ElemType atLE(SizeType idx) const
	{
		static_assert
		(
			IsArith<ElemType>::value,
			"Span::atLE(): `ElemType` must be an arithmetic type."
		);

		if (idx >= getSize())
			throw std::out_of_range("Span::atLE(): `idx >= getSize()`");

		return atLEImpl
		(
			idx,
			std::make_index_sequence<sizeof(ElemType)> {}
		);
	}

	// Performs a big endian read of type `U` at the specified index.
	//
	// NOTE: The index read is in terms of `T`, not `U`, but shouldn't
	// perform an unaligned read, due to reading it out as bytes.
	template<typename U, EnableIf<IsInt<U>::value, bool> = false>
	constexpr CVOf<T, U> atBE(SizeType idx) const
	{
		auto byteIdx = idx * sizeof(T);
		if ((byteIdx / sizeof(U)) >= getSizeAs<U>())
			throw std::out_of_range("Span::atBE<U>(): `idx >= getSizeAs<U>()`");
		constexpr auto size = std::max<SizeType>
		(
			sizeof(U) / sizeof(T),
			1
		);
		return subSpan(idx, size).template as<U>().atBE(0);
	}

	template<typename U, EnableIf<IsSame<RemoveCV<U>, float>::value, bool> = false>
	constexpr float atBE(SizeType idx) const
	{
		union
		{
			uint32_t from;
			float to;
		} ret;
		ret.from = atBE<uint32_t>(idx);
		return ret.to;
	}

	template<typename U, EnableIf<IsSame<RemoveCV<U>, double>::value, bool> = false>
	constexpr double atBE(SizeType idx) const
	{
		union
		{
			uint64_t from;
			double to;
		} ret;
		ret.from = atBE<uint64_t>(idx);
		return ret.to;
	}

	// Performs a big endian read at the specified index.
	constexpr ElemType atBE(SizeType idx) const
	{
		static_assert
		(
			IsArith<ElemType>::value,
			"Span::atBE(): `ElemType` must be an arithmetic type."
		);

		if (idx >= getSize())
			throw std::out_of_range("Span::atBE(): `idx >= getSize()`");

		return atBEImpl
		(
			idx,
			std::make_index_sequence<sizeof(ElemType)> {}
		);
	}

	constexpr Ref operator[](SizeType i) const
	{
		EXPECT(std::out_of_range, i < getSize());
		return getData()[i];
	}

	constexpr Ref front() const
	{
		EXPECT(std::length_error, !empty());
		return *getData();
	}

	constexpr Ref back() const
	{
		EXPECT(std::length_error, !empty());
		return getData()[getSize() - 1];
	}

	constexpr Span& read(Ref out)
	{
		out = read();
		return *this;
	}

	template<typename U, EnableIf<
	(
		(N == dynExtent || N <= 0) &&
		sizeof(U) >= sizeof(T)
	), bool> = false>
	constexpr Span& read(U& out)
	{
		out = read<U>();
		return *this;
	}

	constexpr Span read(Ref out) const
	{
		out = front();
		return subSpan(1);
	}

	template<typename U, EnableIf<(sizeof(U) >= sizeof(T)), bool> = false>
	constexpr Span read(U& out) const
	{
		out = as<U>().front();
		return subSpan(sizeof(U) / sizeof(T));
	}

	constexpr Ref read()
	{
		static_assert
		(
			N == dynExtent || N <= 0,
			"Span::read(): Non-`const` version requires a dynamic extent."
		);
		Ref ret = front();
		*this = subSpan(1);
		return ret;
	}

	template<typename U, EnableIf<
	(
		(N == dynExtent || N <= 0) &&
		sizeof(U) >= sizeof(T)
	), bool> = false>
	constexpr CVOf<T, U>& read()
	{
		auto _span = as<U>();
		*this = subSpan(sizeof(U) / sizeof(T));
		return _span.front();
	}

	constexpr Span& readLE(Ref out)
	{
		out = readLE();
		return *this;
	}

	template<typename U, EnableIf<
	(
		(N == dynExtent || N <= 0) &&
		sizeof(U) >= sizeof(T)
	), bool> = false>
	constexpr Span& readLE(U& out)
	{
		out = readLE<U>();
		return *this;
	}

	constexpr Span readLE(Ref out) const
	{
		out = atLE(0);
		return subSpan(1);
	}

	template<typename U, EnableIf<(sizeof(U) >= sizeof(T)), bool> = false>
	constexpr Span readLE(U& out) const
	{
		out = atLE<U>(0);
		return subSpan(sizeof(U) / sizeof(T));
	}

	constexpr ElemType readLE()
	{
		static_assert
		(
			N == dynExtent || N <= 0,
			"Span::readLE(): Non-`const` version requires a dynamic "
			"extent."
		);
		auto ret = atLE(0);
		*this = subSpan(1);
		return ret;
	}

	template<typename U, EnableIf<
	(
		(N == dynExtent || N <= 0) &&
		IsArith<U>::value &&
		sizeof(U) >= sizeof(T)
	), bool> = false>
	constexpr U readLE()
	{
		auto ret = atLE<U>(0);
		*this = subSpan(sizeof(U) / sizeof(T));
		return ret;
	}

	constexpr Span& readBE(Ref out)
	{
		out = readBE();
		return *this;
	}

	template<typename U, EnableIf<
	(
		(N == dynExtent || N <= 0) &&
		sizeof(U) >= sizeof(T)
	), bool> = false>
	constexpr Span& readBE(U& out)
	{
		out = readBE<U>();
		return *this;
	}

	constexpr Span readBE(Ref out) const
	{
		out = atBE(0);
		return subSpan(1);
	}

	template<typename U, EnableIf<(sizeof(U) >= sizeof(T)), bool> = false>
	constexpr Span readBE(U& out) const
	{
		out = atBE<U>(0);
		return subSpan(sizeof(U) / sizeof(T));
	}

	constexpr ElemType readBE()
	{
		static_assert
		(
			N == dynExtent || N <= 0,
			"Span::readBE(): Non-`const` version requires a dynamic "
			"extent."
		);
		auto ret = atBE(0);
		*this = subSpan(1);
		return ret;
	}

	template<typename U, EnableIf<
	(
		(N == dynExtent || N <= 0) &&
		IsArith<U>::value &&
		sizeof(U) >= sizeof(T)
	), bool> = false>
	constexpr U readBE()
	{
		auto ret = atBE<U>(0);
		*this = subSpan(sizeof(U) / sizeof(T));
		return ret;
	}

	constexpr ByteSpan readBytes(size_t size) const
	{
		return asBytes().getFirst(size);
	}

	constexpr ByteSpan readBytes(size_t size)
	{
		static_assert
		(
			N == dynExtent || N <= 0,
			"Span::readBytes(): Non-`const` version requires a dynamic "
			"extent."
		);
		auto ret = asBytes().getFirst(size);
		*this = subSpan(size / sizeof(ElemType));
		return ret;
	}

	constexpr Ptr getData() const noexcept
	{
		return storage.getData();
	}

	constexpr Ptr data() const noexcept { return getData(); }
	constexpr Iter begin() const noexcept { return getData(); }
	constexpr Iter end() const noexcept
	{
		return &getData()[getSize()];
	}

	RevIter rbegin() const noexcept { return RevIter(end()); }
	RevIter rend() const noexcept { return RevIter(begin()); }

	constexpr ByteSpan asBytes() const noexcept
	{
		using _Ptr = typename ByteSpan::Ptr;
		return ByteSpan
		{
			reinterpret_cast<_Ptr>(getData()),
			getByteSize()
		};
	}

	constexpr ByteSpan asBytes() noexcept
	{
		using _Ptr = typename ByteSpan::Ptr;
		return ByteSpan
		{
			reinterpret_cast<_Ptr>(getData()),
			getByteSize()
		};
	}

	template<typename U>
	constexpr AsSpan<U> as() const noexcept
	{
		using _Ptr = typename AsSpan<U>::Ptr;
		return AsSpan<U>
		{
			reinterpret_cast<_Ptr>(getData()),
			getByteSize() / sizeof(U)
		};
	}

	template<typename U>
	constexpr AsSpan<U> as() noexcept
	{
		using _Ptr = typename AsSpan<U>::Ptr;
		return AsSpan<U>
		{
			reinterpret_cast<_Ptr>(getData()),
			getByteSize() / sizeof(U)
		};
	}

	#undef EXPECT
};

template<typename T, size_t N>
constexpr Span<T, N> makeSpan(const Span<T, N>& span) noexcept
{
	return span;
}

template<typename T, size_t N>
constexpr Span<T, N> makeSpan(T (&array)[N]) noexcept
{
	return { array };
}

template<typename T, size_t N>
constexpr Span<T, N> makeSpan(const T (&array)[N]) noexcept
{
	return { array };
}

template<typename T, size_t N>
constexpr Span<T, N> makeSpan(std::array<T, N>& array) noexcept
{
	return { array };
}

template<typename T, size_t N>
constexpr Span<T, N> makeSpan(const std::array<T, N>& array) noexcept
{
	return { array };
}

template<typename T>
constexpr Span<RemoveRef
<
	decltype(*Detail::data(std::declval<T&>()))
>> makeSpan(T& cont) noexcept
{
	return { cont };
}

template<typename T>
constexpr Span
<
	const typename T::value_type
> makeSpan(const T& cont) noexcept
{
	return { cont };
}

};
#endif /* UTILS_SPAN_H */
