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

#ifndef BACKENDS_GEOMETRY_3D_H
#define BACKENDS_GEOMETRY_3D_H 1

#include <array>
#include <cmath>
#include <initializer_list>

#include "backends/geometry.h"
#include "swftypes.h"

namespace lightspark
{

// Based on Ruffle's `matrix3d::Matrix3D`.
class Matrix3D
{
private:
	using ArrayType = std::array<number_t, 16>;

	ArrayType data;
public:
	template<typename... Args, EnableIf<sizeof...(Args) == 16, bool> = false>
	constexpr Matrix3D(Args&&... args) : data({ args... }) {}
	constexpr Matrix3D(const ArrayType& _data) : data(_data) {}
	constexpr Matrix3D(const MATRIX& mtx) : data
	({
		mtx.xx, mtx.yx, 0, 0,
		mtx.xy, mtx.yy, 0, 0,
		0, 0, 1, 0,
		mtx.x0, mtx.y0, 0, 1
	}) {}

	MATRIX toMATRIX() const
	{
		return MATRIX
		(
			// xx/a, yx/b
			data[0], data[1],
			// xy/c, yy/d
			data[4], data[5],
			// x0/tx, y0/ty
			data[12], data[13]
		);
	}

	constexpr const ArrayType& getData() const { return data; }
	constexpr ArrayType& getData() { return data; }
	constexpr number_t operator[](size_t i) const { return data[i]; }
	constexpr number_t& operator[](size_t i) { return data[i]; }
};

// Based on Ruffle's `perspective_projection::PerspectiveProjection`.
class PerspectiveProjection
{
private:
	using PerspProj = PerspectiveProjection;

	static constexpr number_t degToRad = M_PI / 180.0;

	// The field of view, in degrees.
	// NOTE: This must be in the range [0, 180].
	number_t fov;

	// The center of the projection.
	Vector2f center;
public:
	PerspProj() : fov(55), center(250, 250) {}
	PerspProj(number_t focalLength, number_t width) : fov(std::atan
	(
		(width / 2) /
		focalLength
	) / degToRad * 2), center(250, 250) {}

	constexpr number_t getFocalLength(number_t width) const
	{
		auto rad = fov * degToRad;
		return (width / 2) * std::tan((M_PI - rad) / 2);
	}

	constexpr Matrix3D toMatrix3D(number_t width) const
	{
		auto focalLength = getFocalLength(width);
		return Matrix3D
		(
			focalLength, 0, 0, 0,
			0, focalLength, 0, 0,
			0, 0, 1, 1,
			0, 0, 0, 0
		);
	}

	constexpr number_t getFOV() const { return fov; }
	constexpr void setFOV(number_t _fov) { fov = _fov; }
	constexpr const Vector2f& getCenter() const { return center; }
	constexpr void setCenter(const Vector2f& _center) { center = _center; }
	constexpr number_t getCenterX() const { return center.x; }
	constexpr void setCenterX(number_t x) { center.x = x; }
	constexpr number_t getCenterY() const { return center.y; }
	constexpr void setCenterY(number_t y) { center.y = y; }
};

}
#endif /* GEOMETRY_3D_H */
