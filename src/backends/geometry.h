/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2009-2013  Alessandro Pignotti (a.pignotti@sssup.it)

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
#ifndef BACKENDS_GEOMETRY_H
#define BACKENDS_GEOMETRY_H 1

#include "compat.h"
#include "swftypes.h"
#include "utils/type_traits.h"
#include <list>
#include <vector>
#include <map>

typedef std::vector<uint64_t> TokenList;
struct NVGcontext;
namespace lightspark
{

template<class T>
class Vector2Tmpl
{

public:
	T x,y;
	Vector2Tmpl():x(0),y(0){}
	Vector2Tmpl(T a, T b):x(a),y(b){}
	template<typename U>
	Vector2Tmpl& operator=(const Vector2Tmpl<U>& r)
	{
		x=r.x;
		y=r.y;
		return *this;
	}
	template<typename U>
	Vector2Tmpl(const Vector2Tmpl<U>& o) : x(o.x),y(o.y) {}
	/* conversion Vector2f -> Vector2 is explicit */
	Vector2Tmpl<int32_t> round() const { return Vector2Tmpl<int32_t>(x,y); }
	template<typename U = double, EnableIf
	<(
		IsFloat<U>::value &&
		IsSame<T, Twips>::value
	), bool> = false>
	Vector2Tmpl<U> toPx() const { return *this; }

	bool operator==(const Vector2Tmpl<T>& v)const{return v.x==x && v.y==y;}
	bool operator!=(const Vector2Tmpl<T>& v)const{return v.x!=x || v.y!=y;}
	bool operator<(const Vector2Tmpl<T>& v) const { return x < v.x || (x == v.x && y < v.y); }
	bool operator>(const Vector2Tmpl<T>& v) const { return v < *this; }
	bool operator<=(const Vector2Tmpl<T>& v) const { return !(*this > v); }
	bool operator>=(const Vector2Tmpl<T>& v) const { return !(*this < v); }
	Vector2Tmpl<T> operator-() const { return Vector2Tmpl<T>(-x,-y); }
	Vector2Tmpl<T> operator-(const Vector2Tmpl<T>& v)const { return Vector2Tmpl<T>(x-v.x,y-v.y);}
	Vector2Tmpl<T> operator+(const Vector2Tmpl<T>& v)const { return Vector2Tmpl<T>(x+v.x,y+v.y);}
	Vector2Tmpl<T> operator*(const Vector2Tmpl<T>& v)const { return Vector2Tmpl<T>(x*v.x,y*v.y);}
	Vector2Tmpl<T> operator/(const Vector2Tmpl<T>& v)const { return Vector2Tmpl<T>(x/v.x,y/v.y);}
	Vector2Tmpl<T> operator/(const T& v)const { return Vector2Tmpl<T>(x/v,y/v);}
	Vector2Tmpl<T>& operator+=(const Vector2Tmpl<T>& v){ x+=v.x; y+=v.y; return *this;}
	Vector2Tmpl<T> operator*(T p)const { return Vector2Tmpl<T>(x*p,y*p);}
	Vector2Tmpl<T>& operator/=(T v) { x/=v; y/=v; return *this;}
	Vector2Tmpl<T> operator*(const MATRIX& mtx) const
	{
		return mtx.multiply2D(*this);
	}

	int dot(const Vector2Tmpl<T>& r) const { return x*r.x+y*r.y;}
	Vector2Tmpl<T> projectInto(const RECT& r) const
	{
		Vector2Tmpl<T> out;
		out.x = maxTmpl<T>(minTmpl<T>(x,r.Xmax),r.Xmin);
		out.y = maxTmpl<T>(minTmpl<T>(y,r.Ymax),r.Ymin);
		return out;
	}
};

template<class T>
std::ostream& operator<<(std::ostream& s, const Vector2Tmpl<T>& v)
{
	s << "{ "<< v.x << ',' << v.y << " }";
	return s;
}

// Based on Ruffle's `swf::types::twips::Twips`.
class Twips
{
private:
	using ValType = int32_t;
	ValType twips;
public:
	// 1px = 20 twips.
	static constexpr ValType twipsPerPx = 20;
	// A `Twips` object with a value of 1px.
	static constexpr Twips onePx() { return twipsPerPx; }
	// A `Twips` object with a value of 0.5px.
	static constexpr Twips halfPx() { return twipsPerPx / 2; }

	constexpr Twips() : twips(0) {}
	constexpr Twips(ValType _twips) : twips(_twips) {}
	template<typename T, EnableIf<IsFloat<T>::value, bool> = false>
	constexpr Twips(T px) : twips(px * twipsPerPx) {}
	constexpr const ValType& getTwips() const { return twips; }

	// Converts the supplied pixels into twips.
	// NOTE: This conversion may be lossy; any value smaller than a twip
	// (0.05px) will be truncated.
	template<typename T, EnableIf<IsArith<T>::value, bool> = false>
	static constexpr Twips fromPx(T px) { return ValType(px * twipsPerPx); }

	// Converts `Twips` into pixels.
	// NOTE: This is a lossless conversion.
	template<typename T = double, EnableIf<IsFloat<T>::value, bool> = false>
	constexpr T toPx() const { return twips / T(twipsPerPx); }

	// Truncates the `Twips` to a pixel.
	constexpr Twips truncToPx() const
	{
		#if 1
		return twips - twips % twipsPerPx;
		#else
		return twips / twipsPerPx * twipsPerPx;
		#endif
	}

	// Rounds the `Twips` to the nearest pixel.
	// NOTE: This rounds halfway cases to the nearest even pixel.
	constexpr Twips roundToEvenPx() const;

	#define BIN_OP(op) \
	constexpr Twips operator op(const Twips& other) const \
	{ \
		return Twips(twips op other.twips); \
	} \
	constexpr Twips& operator op##=(const Twips& other) \
	{ \
		twips op##= other.twips; \
		return *this; \
	}

	#define BIN_OP_INT(op) \
	template<typename T, EnableIf<IsInt<T>::value, bool> = false> \
	constexpr Twips operator op(T other) const \
	{ \
		return Twips(twips op other); \
	} \
	template<typename T, EnableIf<IsInt<T>::value, bool> = false> \
	constexpr Twips& operator op##=(T other) \
	{ \
		twips op##= other; \
		return *this; \
	}

	#define BOOL_BIN_OP(op) \
	constexpr bool operator op(const Twips& other) const \
	{ \
		return twips op other.twips; \
	} \
	template<typename T, EnableIf<IsInt<T>::value, bool> = false> \
	constexpr bool operator op(T other) const \
	{ \
		return twips op other; \
	}

	BIN_OP(+);
	BIN_OP(-);
	BIN_OP_INT(*);
	BIN_OP_INT(/);
	BOOL_BIN_OP(==);
	BOOL_BIN_OP(!=);
	BOOL_BIN_OP(<);
	BOOL_BIN_OP(<=);
	BOOL_BIN_OP(>);
	BOOL_BIN_OP(>=);
	constexpr bool operator!() const { return !twips; }
	constexpr operator bool() const { return bool(twips); }
	constexpr Twips operator-() const { return Twips(-twips); }

	#undef BOOL_BIN_OP
	#undef BIN_OP_INT
	#undef BIN_OP
	template<typename T = ValType, EnableIf<IsInt<T>::value, bool> = false>
	constexpr operator T() const { return twips; }
	template<typename T = double, EnableIf<IsFloat<T>::value, bool> = false>
	constexpr operator T() const { return toPx(); }
};

std::ostream& operator<<(std::ostream& s, const Twips& twips)
{
	return s << twips.toPx();
}

template<typename T, typename = void>
struct Coord;

template<typename T>
struct Coord<T, EnableIf<IsFloat<T>::value>>
{
	static constexpr T invalid = std::numeric_limits<T>::quiet_NaN();
};

template<>
struct Coord<Twips, void> { static constexpr Twips invalid = 0x7fffffff; };

template<typename T>
struct Rect
{
	using VecType = Vector2Tmpl<T>;
	static constexpr T invalidVal = Coord<T>::invalid;
	static constexpr VecType invPoint() { return VecType(invalidVal, invalidVal); }
	static constexpr Rect invalid() { return { invPoint(), invPoint() }; }
	static constexpr Rect zero() { return { VecType(), VecType() }; }

	VecType min;
	VecType max;

	constexpr Rect() : Rect(invalid()) {}
	template<typename U = T>
	constexpr Rect
	(
		const Vector2Tmpl<U>& _min,
		const Vector2Tmpl<U>& _max
	) : min(_min), max(_max) {}

	template<typename U = T>
	constexpr Rect
	(
		const U& minX,
		const U& minY,
		const U& maxX,
		const U& maxY
	) : min(minX, minY), max(maxX, maxY) {}

	template<typename U>
	constexpr Rect(const Rect<U>& r) : min(r.min), max(r.max) {}
	template<typename U>
	constexpr Rect& operator=(const Rect<U>& other)
	{
		min = other.min;
		max = other.max;
		return *this;
	}

	template<typename U = double, EnableIf
	<(
		IsFloat<U>::value &&
		IsSame<T, Twips>::value
	), bool> = false>
	constexpr Rect<U> toPx() const
	{
		return Rect<U>
		(
			min.template toPx<U>(),
			max.template toPx<U>()
		);
	}

	constexpr VecType tl() const { return min; }
	constexpr VecType tr() const { return VecType(max.x, min.y); }
	constexpr VecType bl() const { return VecType(min.x, max.y); }
	constexpr VecType br() const { return max; }
	constexpr VecType size() const { return max - min; }
	constexpr bool isValid() const { return min.x != invalidVal; }
	constexpr bool isPoint() const { return min == max; }
	template<typename U>
	constexpr Vector2Tmpl<U> clamp(const Vector2Tmpl<U>& point) const
	{
		return !isValid() ? point : Vector2Tmpl<U>
		(
			clampTmpl<T>(point.x, min.x, max.x),
			clampTmpl<T>(point.y, min.y, max.y)
		);
	}

	template<typename U>
	constexpr Rect encompass(const Vector2Tmpl<U>& point) const
	{
		return !isValid() ? Rect(point, point) : Rect
		(
			minTmpl<T>(min.x, point.x),
			minTmpl<T>(min.y, point.y),
			maxTmpl<T>(max.x, point.x),
			maxTmpl<T>(max.y, point.y)
		);
	}

	template<typename U>
	constexpr Rect _union(const Rect<U>& r) const
	{
		return !isValid() ? r : Rect
		(
			minTmpl<T>(min.x, r.min.x),
			minTmpl<T>(min.y, r.min.y),
			maxTmpl<T>(max.x, r.max.x),
			maxTmpl<T>(max.y, r.max.y)
		);
	}

	template<typename U>
	constexpr bool intersects(const Rect<U>& r) const
	{
		return isValid() &&
		(
			min.x <= r.max.x &&
			max.x >= r.min.x &&
			min.y <= r.max.y &&
			max.y >= r.min.y
		);
	}

	template<typename U>
	constexpr bool contains(const Vector2Tmpl<U>& point) const
	{
		return point >= min && point <= max;
	}

	template<typename U>
	constexpr bool operator==(const Rect<U>& other) const
	{
		return min == other.min && max == other.max;
	}

	template<typename U>
	constexpr bool operator!=(const Rect<U>& other) const
	{
		return min != other.min || max != other.max;
	}

	template<typename U>
	constexpr Rect grow(const U& amount) const
	{
		return !isValid() ? *this : Rect
		(
			min - amount,
			max + amount
		);
	}

	constexpr Rect operator*(const MATRIX& r) const
	{
		auto p0 = r.multiply2D(tl());
		auto p1 = r.multiply2D(bl());
		auto p2 = r.multiply2D(tr());
		auto p3 = r.multiply2D(br());
		return Rect
		(
			minTmpl(minTmpl(p0.x, p1.x), minTmpl(p2.x, p3.x)),
			minTmpl(minTmpl(p0.y, p1.y), minTmpl(p2.y, p3.y)),
			maxTmpl(maxTmpl(p0.x, p1.x), maxTmpl(p2.x, p3.x)),
			maxTmpl(maxTmpl(p0.y, p1.y), maxTmpl(p2.y, p3.y))
		);
	}

	Rect& operator*=(const MATRIX& r) { return *this = *this * r; }
	template<typename U>
	Rect operator/(const U& value) const { return Rect(min / value, max / value); }
	template<typename U>
	Rect& operator/=(const U& value) { return *this = *this / value; }
	operator RECT() const { return RECT(min.x, max.x, min.y, max.y); }
};

template<>
Rect<Twips>::operator RECT() const
{
	return RECT
	(
		min.x.toPx(),
		max.x.toPx(),
		min.y.toPx(),
		max.y.toPx()
	);
}

template<typename T>
std::ostream& operator<<(std::ostream& s, const Rect<T>& rect)
{
	return
	(
		s << "{ " << rect.min.x << ", " << rect.min.y << ", " <<
		rect.max.x << ", " << rect.max.y << ", " << " }"
	);
}

enum GEOM_TOKEN_TYPE { STRAIGHT=0, CURVE_QUADRATIC, MOVE, SET_FILL, SET_STROKE, CLEAR_FILL, CLEAR_STROKE, CURVE_CUBIC, FILL_KEEP_SOURCE, FILL_TRANSFORM_TEXTURE };

union floatVec
{
	uint64_t key;
	struct
	{
		float x;
		float y;
	} vec;
};

struct GeomToken
{
	union
	{
		GEOM_TOKEN_TYPE type;
		struct
		{
			float x;
			float y;
		} vec;
		const FILLSTYLE*  fillStyle; // make sure the pointer is valid until rendering is done
		const LINESTYLE2* lineStyle; // make sure the pointer is valid until rendering is done
		number_t value;
		uint64_t uval;// this is used to have direct access to the value as it is stored in a vector<uint64_t> for performance
	};
	GeomToken(GEOM_TOKEN_TYPE t):type(t) {}
	GeomToken(floatVec& v)
	{
		vec.x = v.vec.x;
		vec.y = v.vec.y;
	}
	GeomToken(uint64_t v, bool /*uint64_indicator*/)
	{
		uval = v;
	}
	GeomToken(const FILLSTYLE& fs):fillStyle(&fs) {}
	GeomToken(const LINESTYLE2& ls):lineStyle(&ls) {}
	GeomToken(number_t val):value(val) {}
	GeomToken(const Vector2& _vec)
	{
		vec.x=_vec.x;
		vec.y=_vec.y;
	}
};
struct fillstylecache
{
	FILLSTYLE style;
	fillstylecache* next;
	fillstylecache(const FILLSTYLE& fs):style(fs),next(nullptr)
	{
	}
	~fillstylecache()
	{
		if (next)
			delete next;
	}
};
struct linestylecache
{
	LINESTYLE2 style;
	linestylecache* next;
	linestylecache(const LINESTYLE2& ls):style(ls),next(nullptr)
	{
	}
	~linestylecache()
	{
		if (next)
			delete next;
	}
};
class tokenListRef : public RefCountable
{
	fillstylecache* fillStyles;
	linestylecache* lineStyles;
public:
	TokenList tokens;
	tokenListRef():fillStyles(nullptr),lineStyles(nullptr)
	{
	}
	~tokenListRef();
	FILLSTYLE& addFillStyle(const FILLSTYLE& fs);
	LINESTYLE2& addLineStyle(const LINESTYLE2& ls);
	void clone(tokenListRef* source);
};

struct tokensVector
{
	_NR<tokenListRef> filltokens;
	_NR<tokenListRef> stroketokens;
	NVGcontext* nvgctxt;
	tokensVector* next;
	MATRIX startMatrix;
	RECT boundsRect;
	RGBA color;
	bool isGlyph;
	bool isFilled; // indicates if this tokensVector was filled with tokens, even if no tokens were generated (e.g. glyph for "space" character)
	tokensVector():	nvgctxt(nullptr), next(nullptr), boundsRect(INT32_MAX,INT32_MIN,INT32_MAX,INT32_MIN), isGlyph(false), isFilled(false)
	{
	}
	~tokensVector();

	void clear();
	void destruct();
	bool empty() const
	{
		return (!filltokens || filltokens->tokens.empty()) && (!stroketokens || stroketokens->tokens.empty()) && (!next || next->empty());
	}
	uint32_t size() const
	{
		return (filltokens ? filltokens->tokens.size() : 0) + (stroketokens ? stroketokens->tokens.size() : 0) + (next ? next->size() : 0);
	}
	bool hitTest(SystemState* sys, const Vector2f& point, float scaling, bool checkAlpha);
};

std::ostream& operator<<(std::ostream& s, const Vector2& p);

}

#endif /* BACKENDS_GEOMETRY_H */
