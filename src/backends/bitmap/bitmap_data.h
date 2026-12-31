/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2012-2013  Alessandro Pignotti (a.pignotti@sssup.it)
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

#ifndef BACKENDS_BITMAP_BITMAP_DATA_H
#define BACKENDS_BITMAP_BITMAP_DATA_H 1

#include <array>
#include <set>
#include <utility>

#include "backends/geometry.h"
#include "smartrefs.h"
#include "utils/optional.h"
#include "utils/span.h"

namespace lightspark
{

class Bitmap;
class BitmapContainer;
class BitmapRef;
class ColorTransform;
class DisplayObject;
class Filter;
class SystemState;

enum class BitmapChannelOptions : uint8_t
{
	Red = 1 << 0,
	Green = 1 << 1,
	Blue = 1 << 2,
	RGB = Red | Green | Blue,
};

enum class ThresholdOp
{
	Equal,
	NotEqual,
	LessThan,
	LessEq,
	GreaterThan,
	GreaterEq,
};

using BitmapChannelOpts = BitmapChannelOptions;
using Vector2u = Vector2Tmpl<uint32_t>;

class BitmapData : public RefCountable
{
private:
	SystemState* sys;
	_NR<BitmapContainer> pixels;
	_NR<BitmapRef> temporaryBitmap;
	size_t locked;
	bool needsUpload;
	bool transparent;
	//Avoid cycles by not using automatic references
	//Bitmap will take care of removing itself when needed
	std::set<std::reference_wrapper<Bitmap>> users;

	friend class ASBitmapData;
	friend class AVM1BitmapData;
	void notifyUsers();
public:
	BitmapData(SystemState* _sys, const Vector2u& size = Vector2u());
	BitmapData(SystemState* _sys, _R<BitmapContainer> _pixels);
	BitmapData(const BitmapData& other);
	_NR<BitmapContainer> getBitmapContainer() const;
	Bitmap* getRenderCallBitmap();
	uint32_t getWidth() const { return getSize().x; }
	uint32_t getHeight() const { return getSize().y; }
	Vector2u getSize() const;
	Rect<uint32_t> getRect() const
	{
		return Rect<uint32_t>(Vector2u(), getSize());
	}

	// Determines if the supplied size is valid.
	//
	// This enforces the same limits on `BitmapData`'s per the AS docs.
	// Specifically, from
	// `https://help.adobe.com/en_US/FlashPlatform/reference/actionscript/3/flash/display/BitmapData.html`:
	//
	// "In AIR 1.5 and Flash Player 10, the maximum size for a BitmapData
	// object is 8,191 pixels in width or height, and the total number
	// of pixels cannot exceed 16,777,215 pixels. (So, if a BitmapData
	// object is 8,191 pixels wide, it can only be 2,048 pixels high.)
	// In Flash Player 9 and earlier and AIR 1.1 and earlier, the
	// limitation is 2,880 pixels in height and 2,880 in width. Starting
	// with AIR 3 and Flash player 11, the size limits for a BitmapData
	// object have been removed. The maximum size of a bitmap is now
	// dependent on the operating system."
	//
	// Along with those limits, the Ruffle team found the following
	// undocumented limits:
	//
	// - A width/height of `0` is invalid on all versions.
	// - A width/height bigger than `0x6666666` is invalid on all
	// versions.
	// - A pixel count (of any width/height) bigger than `0x20000000`
	// is invalid on all versions.
	//
	// All of these limits are currently enforced.
	static bool isValidSize(uint8_t swfVersion, const Vector2u& size);

	bool hasUsers() const { return !users.empty(); }
	void addUser(Bitmap& bitmap, bool startUpload = true);
	void removeUser(Bitmap& bitmap);
	void checkForUpload();
	/*
	 * Utility method to draw a DisplayObject on the surface
	 */
	void drawDisplayObject
	(
		DisplayObject* obj,
		const MATRIX& initialMatrix,
		bool smoothing,
		const AS_BLENDMODE& blendMode,
		Optional<const ColorTransform&> ct,
		Optional<const Rect<Twips>&> clipRect,
		bool needsCopy,
		Optional<const RGBA&> fillColor = {},
		uint8_t qualityFactor = 1
	);

	_NR<BitmapData> clone();

	bool isDisposed() const { return pixels.isNull(); }
	void dispose();
	void copyPixels
	(
		_R<BitmapData> source,
		const Rect<int32_t>& srcRect,
		const Vector2& destPoint,
		bool mergeAlpha
	);

	void copyPixels
	(
		_R<BitmapData> source,
		const Rect<int32_t>& srcRect,
		const Vector2& destPoint,
		_R<BitmapData> alphaBitmap,
		const Vector2f& alphaPoint,
		bool mergeAlpha
	);

	void copyPixelsToBuffer
	(
		const Rect<int32_t>& rect,
		std::vector<uint32_t>& data
	);

	void fillRect(const Rect<int32_t>& rect, const RGBA& color);
	bool hitTestBitmap
	(
		const Vector2& point,
		uint8_t threshold,
		_R<BitmapData> other,
		const Vector2& otherPoint,
		uint8_t otherThreshold
	);

	bool hitTestRect
	(
		const Vector2& point,
		uint8_t threshold,
		const Vector2& size
	);

	bool hitTestPoint(const Vector2& point, uint8_t threshold);
	bool isTransparent() const { return transparent; }
	void scroll(const Vector2& pos);
	void copyChannel
	(
		_R<BitmapData> source,
		const Vector2& destPoint,
		const Rect<int32_t>& srcRect,
		size_t srcChannel,
		size_t destChannel
	);

	void lock() { ++locked; }
	void unlock();
	void histogram
	(
		Optional<const Rect<int32_t>&> rect,
		std::array<std::array<uint32_t, 256>, 4>& arr
	);

	Rect<uint32_t> getColorBoundsRect
	(
		bool findColor,
		uint32_t mask,
		const RGBA& color
	);

	void getPixels
	(
		const Rect<int32_t>& rect,
		std::vector<uint32_t>& data
	);

	void setPixels
	(
		const Rect<int32_t>& rect,
		Span<uint32_t> data
	);

	void colorTransform
	(
		const Rect<int32_t>& rect,
		const CXFORMWITHALPHA& cxform
	);

	_NR<BitmapData> compare(_R<BitmapData> source);
	void applyFilter
	(
		_R<BitmapData> source,
		const Vector2& destPoint,
		const Rect<int32_t>& srcRect,
		const Filter& filter
	);

	void noise
	(
		uint32_t randomSeed,
		uint8_t low,
		uint8_t high,
		const BitmapChannelOptions& opts,
		bool grayScale
	);

	void perlinNoise
	(
		const Vector2f& base,
		size_t numOctaves,
		uint32_t randomSeed,
		bool stitch,
		bool fractalNoise,
		const BitmapChannelOptions& opts,
		bool grayScale,
		Span<Vector2f> offsets
	);

	size_t getThreshold
	(
		_R<BitmapData> source,
		const Rect<int32_t>& srcRect,
		const Vector2& destPoint,
		const ThresholdOp& op,
		size_t threshold,
		const RGBA& color,
		uint32_t mask,
		bool copySource
	);

	void merge
	(
		_R<BitmapData> source,
		const Vector2& destPoint,
		const Rect<int32_t>& srcRect,
		const RGBA& mult
	);

	void paletteMap
	(
		_R<BitmapData> source,
		const Rect<int32_t>& srcRect,
		const Vector2& destPoint,
		const std::array<uint32_t, 256>& redArray,
		const std::array<uint32_t, 256>& greenArray,
		const std::array<uint32_t, 256>& blueArray,
		const std::array<uint32_t, 256>& alphaArray
	);

	uint32_t pixelDissolve
	(
		_R<BitmapData> source,
		const Rect<int32_t>& srcRect,
		const Vector2& destPoint,
		uint32_t randomSeed,
		size_t numPixels,
		const RGBA& fillColor
	);
};

}
#endif /* BACKENDS_BITMAP_BITMAP_DATA_H */
