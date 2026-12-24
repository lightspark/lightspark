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

#include <cmath>
#include <initializer_list>

#include "backends/geometry.h"
#include "display_object/TextField.h"
#include "gc/context.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/array.h"
#include "scripting/avm1/object/object.h"
#include "scripting/avm1/prop.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/toplevel/TextFormat.h"
#include "tiny_string.h"
#include "utils/optional.h"

using namespace lightspark;

// Based on Ruffle's `avm1::globals::text_format` crate.

AVM1TextFormat::AVM1TextFormat(AVM1Activation& act) : AVM1Object
(
	act,
	act.getPrototypes().textFormat->proto
) {}

constexpr auto protoFlags =
(
	AVM1PropFlags::DontEnum |
	AVM1PropFlags::DontDelete
);

#define o(func) AVM1TextFormat::func

static constexpr auto protoDecls =
{
	AVM1_FUNCTION_TYPE_PROTO(AVM1TextFormat, getTextExtent, protoFlags),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, font, Font),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, size, Size),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, color, Color),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, url, URL),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, target, Target),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, bold, Bold),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, italic, Italic),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, underline, Underline),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, align, Align),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, leftMargin, LeftMargin),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, rightMargin, RightMargin),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, indent, Indent),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, leading, Leading),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, blockIndent, BlockIndent),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, tabStops, TabStops),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, bullet, Bullet),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, display, Display),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, kerning, Kerning),
	AVM1_PROPERTY_TYPE_PROTO(AVM1TextFormat, letterSpacing, LetterSpacing)
};

#undef o

GcPtr<AVM1SystemClass> AVM1TextFormat::createClass
(
	AVM1DeclContext& ctx,
	const GcPtr<AVM1Object>& superProto
)
{
	auto _class = ctx.makeNativeClass(ctor, nullptr, superProto);

	ctx.definePropsOn(_class->proto, protoDecls);
	return _class;
}

template<typename T, EnableIf<IsOptional<RemoveCVRef<T>>::value, bool> = false>
static void unpackArgsAsInt32(AVM1ArgUnpacker& unpacker, T& val)
{
	val = unpacker.tryUnpack<int32_t>();
}

template<typename T, typename... Args, EnableIf<Conj
<
	IsOptional<RemoveCVRef<T>>,
	IsOptional<RemoveCVRef<Args>>...
>::value, bool> = false>
static void unpackArgsAsInt32
(
	AVM1ArgUnpacker& unpacker,
	T& val,
	Args&&... args
)
{
	val = unpacker.tryUnpack<int32_t>();
	unpackArgsAsInt32(unpacker, std::forward<Args>(args)...);
}

template<typename T, EnableIf<IsFloat<T>::value, bool> = false>
static int32_t roundToEven(const T& val)
{
	#if __has_builtin(__builtin_roundeven)
	return __builtin_roundeven(val);
	#else
	if (FLT_ROUNDS != FE_TONEAREST)
		std::fesetround(FE_TONEAREST);
	return std::nearbyint(val);
	#endif
}

AVM1_FUNCTION_BODY(AVM1TextFormat, ctor)
{
	auto th = _this->as<AVM1TextFormat>();
	if (th == nullptr)
		return _this;

	AVM1_ARG_UNPACK_NAMED(unpacker);
	unpacker(th->font);
	th->fontSize = unpacker.tryUnpack<int32_t>();
	unpacker.unpackArgs
	(
		th->fontColor,
		th->bold,
		th->italic,
		th->underline,
		th->url,
		th->target,
		th->align
	);

	unpackArgsAsInt32
	(
		unpacker,
		th->leftMargin,
		th->rightMargin,
		th->indent,
		th->leading
	);

	th->display = TextDisplay::Block;
	return _this;
}

AVM1_FUNCTION_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, getTextExtent)
{
	tiny_string text;
	Optional<number_t> width;
	AVM1_ARG_UNPACK(text)(width);

	TextField textField
	(
		act.getSys(),
		act.getBaseClip().getMovie(),
		Vector2Twips(),
		Vector2Twips(width.valueOr(0), 0)
	);

	textField.setAutoSize(AS_LEFT);
	textField.setWordWrap(width.hasValue());
	textField.setNewTextFormat(_this);
	textField.setText(text);

	const auto& metrics = textField.tryGetMetrics().valueOrThrow
	(
		"TextFormat.getTextExtent(): "
		"All text boxes must have at least 1 line."
	);

	auto ret = NEW_GC_PTR(act.getGcCtx(), AVM1Object(act));
	ret->setData(act, "ascent", metrics.ascent.toPx());
	ret->setData(act, "descent", metrics.descent.toPx());
	ret->setData(act, "width", metrics.size.x.toPx());
	ret->setData(act, "height", metrics.size.y.toPx());
	ret->setData(act, "textFieldHeight", textField.getHeight().toPx());
	ret->setData(act, "textFieldWidth", textField.getWidth().toPx());
	return ret;
}

#define TEXT_FORMAT_GETTER(name, func) AVM1_GETTER_TYPE_BODY \
( \
	AVM1TextFormat, \
	AVM1TextFormat, \
	func \
) \
{ \
	return _this->name.transformOr(AVM1Value::nullVal); \
}

#define TEXT_FORMAT_GETTER_TWIPS(name, func) AVM1_GETTER_TYPE_BODY \
( \
	AVM1TextFormat, \
	AVM1TextFormat, \
	func \
) \
{ \
	const auto& nullVal = AVM1Value::nullVal; \
	return _this->name.transformOr(nullVal, [&](const auto& val) \
	{ \
		return val.toPx(); \
	}); \
}

#define TEXT_FORMAT_SETTER_TWIPS(name, func) \
	TEXT_FORMAT_SETTER(name, func, Twips::fromPx \
	( \
		act.getSwfVersion() < 8 ? \
		value.toInt32(act) : \
		roundToEven(value.toNumber(act)) \
	))

#define TEXT_FORMAT_SETTER(name, func, val) AVM1_SETTER_TYPE_BODY \
( \
	AVM1TextFormat, \
	AVM1TextFormat, \
	func \
) \
{ \
	if (value.isNullOrUndefined()) \
		_this->name.reset(); \
	else \
		_this->name = val; \
}

#define TEXT_FORMAT_SETTER_BOOL(name, func) \
	TEXT_FORMAT_SETTER(name, func, value.toBool(act.getSwfVersion()))
#define TEXT_FORMAT_SETTER_STR(name, func) \
	TEXT_FORMAT_SETTER(name, func, value.toString(act))
#define TEXT_FORMAT_SETTER_NUMBER(name, func) \
	TEXT_FORMAT_SETTER(name, func, value.toNumber(act))

#define TEXT_FORMAT_PROP(name, func, val) \
	TEXT_FORMAT_GETTER(name, func); \
	TEXT_FORMAT_SETTER(name, func, val)

#define TEXT_FORMAT_PROP_BOOL(name, func) \
	TEXT_FORMAT_GETTER(name, func); \
	TEXT_FORMAT_SETTER_BOOL(name, func)

#define TEXT_FORMAT_PROP_STR(name, func) \
	TEXT_FORMAT_GETTER(name, func); \
	TEXT_FORMAT_SETTER_STR(name, func)

#define TEXT_FORMAT_PROP_NUMBER(name, func) \
	TEXT_FORMAT_GETTER(name, func); \
	TEXT_FORMAT_SETTER_NUMBER(name, func)

#define TEXT_FORMAT_PROP_TWIPS(name, func) \
	TEXT_FORMAT_GETTER_TWIPS(name, func); \
	TEXT_FORMAT_SETTER_TWIPS(name, func)


TEXT_FORMAT_PROP(font, Font, value.toString(act).substr(0, 64));
TEXT_FORMAT_PROP_TWIPS(fontSize, Size);
AVM1_GETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, Color)
{
	const auto& nullVal = AVM1Value::nullVal;
	return _this->fontColor.transformOr(nullVal, [&](const auto& val)
	{
		return number_t(val.toUInt());
	});
}

TEXT_FORMAT_SETTER(fontColor, Color, RGBA(value.toUInt32(act)));
TEXT_FORMAT_PROP_STR(url, URL);
TEXT_FORMAT_PROP_STR(target, Target);
TEXT_FORMAT_PROP_BOOL(bold, Bold);
TEXT_FORMAT_PROP_BOOL(italic, Italic);
TEXT_FORMAT_PROP_BOOL(underline, Underline);
AVM1_GETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, Align)
{
	const auto& nullVal = AVM1Value::nullVal;
	return _this->align.transformOr(nullVal, [&](const auto& align)
	{
		switch (align)
		{
			default: return AVM1Value::nullVal; break;
			case TextAlign::Left: return "left"; break;
			case TextAlign::Right: return "right"; break;
			case TextAlign::Center: return "center"; break;
			case TextAlign::Justify: return "justify"; break;
		}
	});
}

AVM1_SETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, Align)
{
	if (value.isNullOrUndefined())
		return;

	auto align = value.toString(act);
	if (align.caselessEquals("left"))
		_this->align = TextAlign::Left;
	else if (align.caselessEquals("right"))
		_this->align = TextAlign::Right;
	else if (align.caselessEquals("Center"))
		_this->align = TextAlign::Center;
	else if (align.caselessEquals("justify"))
		_this->align = TextAlign::Justify;
}

TEXT_FORMAT_PROP_TWIPS(leftMargin, LeftMargin);
TEXT_FORMAT_PROP_TWIPS(rightMargin, RightMargin);
TEXT_FORMAT_PROP_TWIPS(indent, Indent);
TEXT_FORMAT_PROP_TWIPS(leading, Leading);
TEXT_FORMAT_PROP_TWIPS(blockIndent, BlockIndent);
AVM1_GETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, TabStops)
{
	const auto& nullVal = AVM1Value::nullVal;
	return _this->tabStops.transformOr(nullVal, [&](const auto& tabStops)
	{
		std::vector<AVM1Value> ret
		(
			tabStops.begin(),
			tabStops.end()
		);

		return NEW_GC_PTR(act.getGcCtx(), AVM1Array(act, ret));
	});
}

AVM1_SETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, TabStops)
{
	if (!value.is<AVM1Object>())
	{
		_this->tabStops.reset();
		return;
	}

	std::vector<number_t> tabStops;
	auto obj = value.toObject(act);
	size_t size = obj->getLength(act);
	tabStops.reserve(size);

	for (size_t i = 0; i < size; ++i)
	{
		auto elem = obj->getElement(act, i);
		tabStops.emplace_back(roundToEven(elem.toNumber(act)));
	}

	_this->tabStops = tabStops;
}

TEXT_FORMAT_PROP_BOOL(bullet, Bullet);
AVM1_GETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, Display)
{
	const auto& nullVal = AVM1Value::nullVal;
	return _this->display.transformOr(nullVal, [&](const auto& display)
	{
		switch (display)
		{
			default: return nullVal; break;
			case TextDisplay::Block: return "block"; break;
			case TextDisplay::Inline: return "inline"; break;
			case TextDisplay::None: return "none"; break;
		}
	});
}

AVM1_SETTER_TYPE_BODY(AVM1TextFormat, AVM1TextFormat, Display)
{
	if (value.isNullOrUndefined())
	{
		_this->display = TextDisplay::Block;
		return;
	}

	auto display = value.toString(act);
	if (display == "none")
		_this->display = TextDisplay::None;
	else if (display == "inline")
		_this->display = TextDisplay::Inline;
	else
		_this->display = TextDisplay::Block;
}

TEXT_FORMAT_PROP_BOOL(kerning, Kerning);
TEXT_FORMAT_PROP_NUMBER(letterSpacing, LetterSpacing);
