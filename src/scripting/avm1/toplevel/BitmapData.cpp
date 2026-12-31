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

#include <initializer_list>

#include "3rdparty/perlinnoise/PerlinNoise.hpp"
#include "backends/graphics.h"
#include "backends/bitmap/bitmap_container.h"
#include "backends/bitmap/bitmap_data.h"
#include "display_object/Bitmap.h"
#include "display_object/DisplayObject.h"
#include "display_object/MovieClip.h"
#include "gc/context.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/array.h"
#include "scripting/avm1/prop.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/toplevel/BitmapData.h"
#include "scripting/avm1/toplevel/BitmapFilter.h"
#include "scripting/avm1/toplevel/Matrix.h"
#include "swf.h"
#include "swf_movie.h"
#include "swftypes.h"
#include "tiny_string.h"
#include "utils/optional.h"
#include "utils/type_traits.h"

using namespace lightspark;

// Based on Ruffle's `avm1::globals::bitmap_data` crate.

AVM1BitmapData::AVM1BitmapData
(
	GcContext& ctx,
	const Optional<AVM1Value>& proto,
	const _R<BitmapData>& _data
) : AVM1Object(ctx, proto), data(_data)
{
}

_R<BitmapData> AVM1BitmapData::getData() const
{
	return data;
}

_NR<BitmapContainer> AVM1BitmapData::getContainer() const
{
	return data->getBitmapContainer();
}

bool AVM1BitmapData::isDisposed() const
{
	return data->isDisposed();
}

#define BITMAP_DATA_GETTER(func) BITMAP_DATA_FUNC(get##func)

#define BITMAP_DATA_FUNC(func) CONSTEXPR_LAMBDA((AVM1_FUNCTION_ARGS) \
{ \
	auto bitmapData = _this->as<AVM1BitmapData>(); \
	if (bitmapData == nullptr || bitmapData->isDisposed()) \
		return AVM1Value(-1.0); \
	return o(func)(act, _MGC(bitmapData), args); \
})

#define BITMAP_DATA_GETTER_PROTO(name, funcName, ...) \
	AVM1Decl(#name, BITMAP_DATA_GETTER(funcName), ##__VA_ARGS__)

#define BITMAP_DATA_FUNCTION_PROTO(name, ...) \
	AVM1Decl(#name, BITMAP_DATA_FUNC(name), ##__VA_ARGS__)

#define o(func) AVM1BitmapData::func

static constexpr auto protoDecls =
{
	BITMAP_DATA_GETTER_PROTO(height, Height),
	BITMAP_DATA_GETTER_PROTO(width, Width),
	BITMAP_DATA_GETTER_PROTO(transparent, Transparent),
	BITMAP_DATA_GETTER_PROTO(rectangle, Rectangle),
	BITMAP_DATA_FUNCTION_PROTO(getPixel),
	BITMAP_DATA_FUNCTION_PROTO(getPixel32),
	BITMAP_DATA_FUNCTION_PROTO(setPixel),
	BITMAP_DATA_FUNCTION_PROTO(setPixel32),
	BITMAP_DATA_FUNCTION_PROTO(copyChannel),
	BITMAP_DATA_FUNCTION_PROTO(fillRect),
	BITMAP_DATA_FUNCTION_PROTO(clone),
	BITMAP_DATA_FUNCTION_PROTO(dispose),
	BITMAP_DATA_FUNCTION_PROTO(floodFill),
	BITMAP_DATA_FUNCTION_PROTO(noise),
	BITMAP_DATA_FUNCTION_PROTO(colorTransform),
	BITMAP_DATA_FUNCTION_PROTO(getColorBoundsRect),
	BITMAP_DATA_FUNCTION_PROTO(perlinNoise),
	BITMAP_DATA_FUNCTION_PROTO(applyFilter),
	BITMAP_DATA_FUNCTION_PROTO(draw),
	BITMAP_DATA_FUNCTION_PROTO(hitTest),
	BITMAP_DATA_FUNCTION_PROTO(generateFilterRect),
	BITMAP_DATA_FUNCTION_PROTO(copyPixels),
	BITMAP_DATA_FUNCTION_PROTO(merge),
	BITMAP_DATA_FUNCTION_PROTO(paletteMap),
	BITMAP_DATA_FUNCTION_PROTO(pixelDissolve),
	BITMAP_DATA_FUNCTION_PROTO(scroll),
	BITMAP_DATA_FUNCTION_PROTO(threshold),
	AVM1_FUNCTION_PROTO(compare)
};

static constexpr auto objDecls =
{
	AVM1_FUNCTION_PROTO(loadBitmap)
};

#undef o
#undef BITMAP_DATA_GETTER
#undef BITMAP_DATA_FUNC
#undef BITMAP_DATA_GETTER_PROTO
#undef BITMAP_DATA_FUNCTION_PROTO

GcPtr<AVM1SystemClass> AVM1BitmapData::createClass
(
	AVM1DeclContext& ctx,
	const GcPtr<AVM1Object>& superProto
)
{
	auto _class = ctx.makeNativeClass(ctor, nullptr, superProto);
	ctx.definePropsOn(_class->proto, protoDecls);
	ctx.definePropsOn(_class->proto, objDecls);
	return _class;
}

AVM1_FUNCTION_BODY(AVM1BitmapData, ctor)
{
	auto th = _this->as<AVM1BitmapData>();
	if (th == nullptr)
		return AVM1Value::undefinedVal;

	Vector2u size;
	bool transparency;
	uint32_t fillColor;
	AVM1_ARG_CHECK(AVM1_ARG_UNPACK(size.x)(size.y)
	(
		transparency,
		true
	)(fillColor, UINT32_MAX));

	if (!BitmapData::isValidSize(act.getSwfVersion(), size))
	{
		LOG
		(
			LOG_ERROR,
			"AVM1BitmapData::ctor(): "
			"Invalid `BitmapData` size: " << size.x << 'x' <<
			size.y
		);
		return AVM1Value::undefinedVal;
	}

	th->data = _MR(new BitmapData
	(
		act.getSys(),
		size,
		transparency,
		fillColor
	));
	return _this;
}

BITMAP_DATA_GETTER_BODY(Height)
{
	return number_t(_this->data->getHeight());
}

BITMAP_DATA_GETTER_BODY(Width)
{
	return number_t(_this->data->getWidth());
}

BITMAP_DATA_GETTER_BODY(Transparent)
{
	return _this->data->isTransparent();
}

BITMAP_DATA_GETTER_BODY(Rectangle)
{
	auto ctor = act.getPrototypes().rectangle->ctor;
	return ctor->construct(act, makeSpan(InitList<AVM1Value>
	(
		0.0,
		0.0,
		number_t(_this->data->getWidth()),
		number_t(_this->data->getHeight())
	)));
}

BITMAP_DATA_FUNCTION_BODY(getPixel)
{
	Vector2u pos;
	AVM1_ARG_CHECK_RET(AVM1_ARG_UNPACK(pos.x)(pos.y), -1.0);
	auto container = _this->getContainer();
	container->flushRenderCalls(act.getSys()->getRenderThread());
	int32_t ret = container->getPixel(pos, false).toRGB().toUInt();
	return number_t(ret);
}

BITMAP_DATA_FUNCTION_BODY(getPixel32)
{
	Vector2u pos;
	AVM1_ARG_CHECK_RET(AVM1_ARG_UNPACK(pos.x)(pos.y), -1.0);
	auto container = _this->getContainer();
	container->flushRenderCalls(act.getSys()->getRenderThread());
	int32_t ret = container->getPixel(pos, false).toUInt();
	return number_t(ret);
}

BITMAP_DATA_FUNCTION_BODY(setPixel)
{
	Vector2u pos;
	uint32_t color;
	AVM1_ARG_CHECK_RET(AVM1_ARG_UNPACK(pos.x)(pos.y)(color), -1.0);
	auto container = _this->getContainer();
	container->setPixel(pos, color, false, false);
	_this->data->notifyUsers();
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(setPixel32)
{
	Vector2u pos;
	uint32_t color;
	AVM1_ARG_CHECK_RET(AVM1_ARG_UNPACK(pos.x)(pos.y)(color), -1.0);
	auto data = _this->data;
	auto container = _this->getContainer();
	container->setPixel(pos, color, data->isTransparent(), false);
	data->notifyUsers();
	return AVM1Value::undefinedVal;
}

template<typename T, EnableIf<Disj
<
	IsFloat<T>,
	IsSame<T, Twips>
>::value, bool> = false>
static Vector2Tmpl<T> getPoint
(
	AVM1Activation& act,
	const _GC<AVM1Object>& obj
)
{
	return Vector2Tmpl<T>
	(
		obj->getProp(act, "x").toNumber(act),
		obj->getProp(act, "y").toNumber(act)
	);
}

template<typename T, EnableIf<IsInt<T>::value, bool> = false>
static Vector2Tmpl<T> getPoint
(
	AVM1Activation& act,
	const _GC<AVM1Object>& obj
)
{
	return Vector2Tmpl<T>
	(
		obj->getProp(act, "x").toInt<T>(act),
		obj->getProp(act, "y").toInt<T>(act)
	);
}

template<typename T, EnableIf<Disj
<
	IsFloat<T>,
	IsSame<T, Twips>
>::value, bool> = false>
static Rect<T> getRect(AVM1Activation& act, const _GC<AVM1Object>& obj)
{
	return Rect<T>
	(
		obj->getProp(act, "x").toNumber(act),
		obj->getProp(act, "y").toNumber(act),
		obj->getProp(act, "width").toNumber(act),
		obj->getProp(act, "height").toNumber(act)
	);
}

template<typename T, EnableIf<IsInt<T>::value, bool> = false>
static Rect<T> getRect(AVM1Activation& act, const _GC<AVM1Object>& obj)
{
	return Rect<T>
	(
		obj->getProp(act, "x").toInt<T>(act),
		obj->getProp(act, "y").toInt<T>(act),
		obj->getProp(act, "width").toInt<T>(act),
		obj->getProp(act, "height").toInt<T>(act)
	);
}

template<typename T = number_t>
static Optional<Vector2Tmpl<T>> tryGetPoint
(
	AVM1Activation& act,
	const _GC<AVM1Object>& obj
)
{
	if (!obj->hasProp(act, "x") || !obj->hasProp(act, "y"))
		return {};
	return getPoint<T>(act, obj);
}

template<typename T = int32_t>
static Optional<Rect<T>> tryGetRect
(
	AVM1Activation& act,
	const _GC<AVM1Object>& obj
)
{
	if
	(
		!obj->hasProp(act, "x") ||
		!obj->hasProp(act, "y") ||
		!obj->hasProp(act, "width") ||
		!obj->hasProp(act, "height")
	)
		return {};
	return getRect<T>(act, obj);
}

#define SOURCE_BITMAP(name) \
	_NGC<AVM1BitmapData> name; \
	AVM1_ARG_CHECK_RET(unpacker(name), -2.0); \
	if (name.isNull()) \
		return -2.0; \
	if (name->data->isDisposed()) \
		return -3.0

#define RECT_ARG(name, errorVal) \
	auto name = tryGetRect<> \
	( \
		act, \
		unpacker.unpack<_GC<AVM1Object>>() \
	); \
	if (!name.hasValue()) \
		return errorVal
#define POINT_ARG(name, T) \
	auto name = getPoint<T>(act, unpacker.unpack<_GC<AVM1Object>>())

#define RECT_POINT(pointType, errorVal) \
	RECT_ARG(sourceRect, errorVal); \
	POINT_ARG(destPoint, pointType)

#define SOURCE_RECT_POINT(pointType, errorVal) \
	SOURCE_BITMAP(source); \
	RECT_POINT(pointType, errorVal)

BITMAP_DATA_FUNCTION_BODY(copyChannel)
{
	if (args.size() < 5)
		return -1.0;

	AVM1_ARG_UNPACK_NAMED(unpacker);
	SOURCE_RECT_POINT(int32_t, -4.0);
	int32_t sourceChannel;
	int32_t destChannel;
	unpacker(sourceChannel)(destChannel);

	// TODO: What happens, if `source` is disposed?
	_this->data->copyChannel
	(
		source->data,
		destPoint,
		*sourceRect,
		sourceChannel,
		destChannel
	);
	return -1.0;
}

BITMAP_DATA_FUNCTION_BODY(fillRect)
{
	if (args.size() < 2)
		return -1.0;

	AVM1_ARG_UNPACK_NAMED(unpacker);
	RECT_ARG(rect, -1.0);

	uint32_t color;
	unpacker(color);

	_this->data->fillRect(*rect, color);
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(clone)
{
	return NEW_GC_PTR(act.getGcCtx(), AVM1BitmapData
	(
		act.getGcCtx(),
		_this->getLocalProp(act, "__proto__", false),
		_MR(new BitmapData(*_this->data))
	));
}

BITMAP_DATA_FUNCTION_BODY(dispose)
{
	_this->data->dispose();
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(floodFill)
{
	Vector2 pos;
	uint32_t color;
	AVM1_ARG_CHECK(AVM1_ARG_UNPACK(pos.x)(pos.y)(color));
	_this->getContainer()->floodFill(pos, color);
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(noise)
{	
	if (args.empty())
		return -1.0;

	int32_t seed;
	int32_t low;
	int32_t high;
	BitmapChannelOpts channelOpts;
	bool grayScale;
	AVM1_ARG_UNPACK(seed)(low, 0)(high, 0xff)
	(
		channelOpts,
		BitmapChannelOpts::RGB
	)(grayScale, false);

	high = iclamp(high, 0, 0xff);
	_this->data->noise
	(
		seed,
		iclamp(low, 0, 0xff),
		std::max<uint8_t>(high, low),
		channelOpts,
		grayScale
	);
	return 0.0;
}

BITMAP_DATA_FUNCTION_BODY(draw)
{

	AVM1_ARG_UNPACK_NAMED(unpacker);

	AVM1Value sourceVal;
	MATRIX matrix;
	CXFORMWITHALPHA cxform;
	AS_BLENDMODE blendMode;
	unpacker(sourceVal)(matrix)(cxform)
	(
		blendMode,
		BLENDMODE_NORMAL
	);

	auto clipRect = tryGetRect<Twips>
	(
		act,
		unpacker.unpack<_GC<AVM1Object>>()
	).asRef();

	bool smooth;
	unpacker(smooth, false);

	auto sourceObj = sourceVal.toObject(act);
	auto source = sourceObj->as<DisplayObject>();
	bool needsCopy = false;
	if (source == nullptr && sourceObj->is<AVM1BitmapData>())
	{
		auto bitmapData = sourceObj->as<AVM1BitmapData>();
		if (bitmapData->data->isDisposed())
			return -3.0;
		source = bitmapData->data->getRenderCallBitmap();
		needsCopy = bitmapData->getContainer() == _this->getContainer();
	}
	else
	{
		LOG
		(
			LOG_ERROR,
			"BitmapData.draw(): Unexpected source: object: " <<
			sourceObj->toDebugString() << ", value; " << sourceVal
		);
		_this->data->notifyUsers();
		return -2.0;
	}

	_this->data->drawDisplayObject
	(
		source,
		matrix,
		smooth,
		blendMode,
		cxform,
		clipRect,
		needsCopy
	);

	if (_this->data->hasUsers())
	{
		_this->getContainer()->flushRenderCalls
		(
			act.getSys()->getRenderThread(),
			source->as<Bitmap>()
		);
	}
	_this->data->notifyUsers();
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(applyFilter)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);
	SOURCE_BITMAP(source);

	auto sourceRect = getRect<uint32_t>
	(
		act,
		unpacker.unpack<_GC<AVM1Object>>()
	);

	POINT_ARG(destPoint, uint32_t);

	_NGC<AVM1BitmapFilter> filter;
	unpacker(filter);

	if (filter.isNull())
		return -1.0;

	_this->data->applyFilter
	(
		source->data,
		destPoint,
		sourceRect,
		*filter
	);
	return 0.0;
}

BITMAP_DATA_FUNCTION_BODY(generateFilterRect)
{
	LOG
	(
		LOG_NOT_IMPLEMENTED,
		"AVM1: `BitmapData.generateFilterRect()` is a stub."
	);
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(colorTransform)
{
	if (args.size() < 2)
		return -1.0;

	AVM1_ARG_UNPACK_NAMED(unpacker);
	RECT_ARG(rect, -2.0);

	CXFORMWITHALPHA cxform;
	AVM1_ARG_CHECK_RET(unpacker(cxform), -3.0);

	_this->data->colorTransform(*rect, cxform);
	return -1.0;
}

BITMAP_DATA_FUNCTION_BODY(getColorBoundsRect)
{
	uint32_t mask;
	uint32_t color;
	bool findColor;
	AVM1_ARG_CHECK_RET(AVM1_ARG_UNPACK(mask)(color)
	(
		findColor,
		true
	), -1.0);

	auto rect = _this->data->getColorBoundsRect(findColor, mask, color);

	auto proto = act.getPrototypes().rectangle->ctor;
	return proto->construct(act,
	{
		AVM1Value(number_t(rect.min.x)),
		AVM1Value(number_t(rect.min.y)),
		AVM1Value(number_t(rect.max.x)),
		AVM1Value(number_t(rect.max.y))
	});
}

BITMAP_DATA_FUNCTION_BODY(perlinNoise)
{
	Vector2f base;
	uint32_t numOctaves;
	int32_t randomSeed;
	bool stitch;
	bool fractalNoise;
	BitmapChannelOptions channelOpts;
	bool grayScale;
	auto offsetsObj = AVM1_ARG_UNPACK_MULTIPLE
	(
		base.x,
		base.y,
		numOctaves,
		randomSeed,
		stitch,
		fractalNoise,
		channelOpts,
		grayScale
	).unpack<GcPtr<AVM1Object>>();

	std::vector<Vector2f> offsets;
	offsets.reserve(numOctaves);

	for (size_t i = 0; i < numOctaves; ++i)
	{
		auto elem = offsetsObj->getElement(act, i).as<AVM1Object>();
		if (elem.isNull())
		{
			offsets.emplace_back(0, 0);
			continue;
		}

		offsets.emplace_back
		(
			elem->getProp(act, "x").toNumber(act),
			elem->getProp(act, "y").toNumber(act)
		);
	}

	_this->data->perlinNoise
	(
		base,
		numOctaves,
		randomSeed,
		stitch,
		fractalNoise,
		channelOpts,
		grayScale,
		offsets
	);
	return -1.0;
}

BITMAP_DATA_FUNCTION_BODY(hitTest)
{
	auto getPoint = [&]
	(
		const _GC<AVM1Object>& obj
	) -> Optional<Vector2>
	{
		auto x = obj->getLocalProp(act, "x", false);
		auto y = obj->getLocalProp(act, "y", false);
		if (!x.hasValue() || !y.hasValue())
			return {};
		return Vector2(x->toInt32(act), y->toInt32(act));
	};

	using RectType = std::pair
	<
		Optional<Vector2>,
		Optional<Vector2>
	>;
	auto getRect = [&](const GcPtr<AVM1Object>& obj) -> RectType
	{
		auto point = getPoint(obj);
		auto width = obj->getLocalProp(act, "width", false);
		auto height = obj->getLocalProp(act, "height", false);

		if (!width.hasValue() || !height.hasValue())
			return RectType(point, {});
		return RectType(point, Vector2
		(
			width->toInt32(act),
			height->toInt32(act)
		));
	};

	AVM1_ARG_UNPACK_NAMED(unpacker);
	auto firstPoint = getPoint(unpacker.unpack<GcPtr<AVM1Object>>());

	// NOTE: Despite the AS1/2 docs stating that `hitTest()` returns a
	// `Boolean`, it actually returns a negative int on error conditions.
	if (!firstPoint.hasValue())
	{
		// Invalid `firstPoint`.
		return -2.0;
	}

	int32_t firstAlphaThreshold;
	auto secondObject = unpacker(firstAlphaThreshold).unpack
	<
		GcPtr<AVM1Object>
	>();
	uint8_t firstThreshold = iclamp(firstAlphaThreshold, 0, 0xff);

	// The overloads are based on what type of `Object` `secondObject` is.
	if (secondObject->is<AVM1BitmapData>())
	{
		// `secondObject`'s a `BitmapData`.
		auto bitmapData = secondObject->as<AVM1BitmapData>();
		if (bitmapData->data->isDisposed())
			return -3.0;
		auto secondPoint = getPoint(unpacker.unpack
		<
			GcPtr<AVM1Object>
		>());

		if (!secondPoint.hasValue())
		{
			// Invalid `secondPoint`.
			return -2.0;
		}

		int32_t secondAlphaThreshold;
		unpacker(secondAlphaThreshold);

		return _this->data->hitTestBitmap
		(
			*firstPoint,
			firstThreshold,
			bitmapData->data,
			*secondPoint,
			iclamp(secondAlphaThreshold, 0, 0xff)
		);
	}

	// Figure out what kind of `Object` `secondObject` is, either a
	// `Point`, or `Rectangle`.
	// NOTE: Duck typed "dumb" `Object`s are allowed here.
	auto rect = getRect(secondObject);
	if (!rect.first.hasValue())
	{
		// Invalid `secondObject`.
		return -3.0;
	}

	auto testPoint = *rect.first - *firstPoint;

	// `secondObject`'s a `Rectangle`.
	return rect.second.hasValue() ? _this->data->hitTestRect
	(
		testPoint,
		firstThreshold,
		*rect.second
	// `secondObject`'s a `Point`.
	) : _this->data->hitTestPoint(testPoint, firstThreshold);
}

BITMAP_DATA_FUNCTION_BODY(copyPixels)
{
	if (args.size() < 3)
		return -1.0;

	AVM1_ARG_UNPACK_NAMED(unpacker);
	SOURCE_RECT_POINT(int32_t, -4.0);
	bool mergeAlpha = unpacker.unpackAt<bool>(5, false);
	_NGC<AVM1BitmapData> alphaBitmapData;

	unpacker(alphaBitmapData);
	if (alphaBitmapData.isNull())
	{
		_this->data->copyPixels
		(
			source->data,
			*sourceRect,
			destPoint,
			mergeAlpha
		);
		return 0.0;
	}

	POINT_ARG(alphaPoint, int32_t);
	_this->data->copyPixels
	(
		source->data,
		*sourceRect,
		destPoint,
		alphaBitmapData->data,
		alphaPoint,
		mergeAlpha
	);
	return 0.0;
}

BITMAP_DATA_FUNCTION_BODY(merge)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);
	SOURCE_RECT_POINT(int32_t, -4.0);
	int32_t redMult;
	int32_t greenMult;
	int32_t blueMult;
	int32_t alphaMult;

	unpacker.unpackArgs
	(
		redMult,
		greenMult,
		blueMult,
		alphaMult
	);

	_this->data->merge(source->data, destPoint, *sourceRect, RGBA
	(
		iclamp(redMult, 0, 255),
		iclamp(greenMult, 0, 255),
		iclamp(blueMult, 0, 255),
		iclamp(alphaMult, 0, 255)
	));
	return -1.0;
}

BITMAP_DATA_FUNCTION_BODY(paletteMap)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);
	SOURCE_RECT_POINT(int32_t, -4.0);

	auto getChannel = [&](size_t shift)
	{
		AVM1Value arg;
		unpacker(arg, AVM1Value::nullVal);
		auto obj = arg.as<AVM1Object>();

		std::array<uint32_t, 256> ret = { 0 };
		for (size_t i = 0; i < ret.size(); ++i)
		{
			ret[i] = !obj.isNull() ? obj->getElement
			(
				act,
				i
			// NOTE: `i << shift` is an "identity mapping", which is
			// needed because the AS1/2 docs state that channels which
			// don't have an associated array are simply copied over.
			).toUInt32(act) : i << shift;
		}
		return ret;
	};

	_this->data->paletteMap
	(
		source->data,
		*sourceRect,
		destPoint,
		// `redArray`.
		getChannel(16),
		// `greenArray`.
		getChannel(8),
		// `blueArray`.
		getChannel(0),
		// `alphaArray`.
		getChannel(24)
	);
	return -1.0;
}

BITMAP_DATA_FUNCTION_BODY(pixelDissolve)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);
	SOURCE_RECT_POINT(int32_t, -4.0);
	int32_t randomSeed;
	int32_t numPixels;
	uint32_t fillColor;
	AVM1_ARG_CHECK_RET(unpacker
	(
		randomSeed,
		0
	// NOTE: Despite the AS1/2 docs stating that `numPixels` defaults to
	// 1/30 of `source`'s area, Flash Player treats it as a no-op, and
	// returns `0`.
	)(numPixels)(fillColor, 0), 0.0);

	return number_t(_this->data->pixelDissolve
	(
		source->data,
		*sourceRect,
		destPoint,
		randomSeed,
		numPixels,
		fillColor
	));
}

BITMAP_DATA_FUNCTION_BODY(scroll)
{
	Vector2 pos;
	AVM1_ARG_UNPACK(pos.x)(pos.y);

	_this->data->scroll(pos);
	return AVM1Value::undefinedVal;
}

BITMAP_DATA_FUNCTION_BODY(threshold)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);

	SOURCE_RECT_POINT(int32_t, -4.0);
	ThresholdOp operation;
	AVM1_ARG_CHECK_RET(unpacker.unpackArgsNoError
	(
		source,
		*sourceRect,
		destPoint
	// Bail early, if `operation` isn't a valid string.
	)(operation), 0.0);

	uint32_t threshold;
	uint32_t color;
	uint32_t mask;
	bool copySource;
	unpacker(threshold)(color, 0)(mask, UINT32_MAX)(copySource, false);

	return number_t(_this->data->getThreshold
	(
		source->data,
		*sourceRect,
		destPoint,
		operation,
		threshold,
		color,
		mask,
		copySource
	));
}

AVM1_FUNCTION_BODY(AVM1BitmapData, compare)
{
	enum class CompareErrors : int32_t
	{
		Equivalent = 0,
		NonBitmap = -1,
		DisposedBitmap = -2,
		DifferentWidths = -3,
		DifferentHeights = -4,
	};

	auto bitmapData = _this->as<AVM1BitmapData>();
	if (bitmapData == nullptr)
		return number_t(CompareErrors::NonBitmap);

	if (bitmapData->data->isDisposed())
	{
		// NOTE: Despite the AS1/2 docs stating that `-2` should be
		// returned here, Flash Player actually returns `-1` instead.
		return number_t(CompareErrors::NonBitmap);
	}

	_NGC<AVM1BitmapData> source;
	// NOTE: Despite the AS1/2 docs stating that `-1` should be returned
	// here, Flash Player actually returns `-2` instead.
	AVM1_ARG_CHECK_RET
	(
		AVM1_ARG_UNPACK(source),
		number_t(CompareErrors::DisposedBitmap)
	);

	if (source->data->isDisposed())
		return number_t(CompareErrors::DisposedBitmap);

	if (bitmapData->data->getWidth() != source->data->getWidth())
		return number_t(CompareErrors::DifferentWidths);

	if (bitmapData->data->getHeight() != source->data->getHeight())
		return number_t(CompareErrors::DifferentHeights);
	auto ret = bitmapData->data->compare(source->data);

	if (ret.isNull())
		return number_t(CompareErrors::Equivalent);

	return NEW_GC_PTR(act.getGcCtx(), AVM1BitmapData
	(
		act.getGcCtx(),
		_this->getLocalProp(act, "__proto__", false),
		bitmapData->data
	));
}

AVM1_FUNCTION_BODY(AVM1BitmapData, loadBitmap)
{
	tiny_string name;
	AVM1_ARG_UNPACK(name);
	auto& movie = act.getTargetOrRootClip().getMovie();
	auto tag = dynamic_cast<BitmapTag*>
	(
		movie.dictionaryLookupByName(name)
	);

	if (tag == nullptr)
		return AVM1Value::undefinedVal;
	return tag->getAVM1Instance();
}
