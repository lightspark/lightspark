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

#include "display_object/Button.h"
#include "display_object/DisplayObject.h"
#include "display_object/InteractiveObject.h"
#include "gc/context.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/display_object.h"
#include "scripting/avm1/prop.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/toplevel/Button.h"
#include "scripting/avm1/toplevel/MovieClip.h"
#include "swf_movie.h"
#include "tiny_string.h"
#include "utils/optional.h"

using namespace lightspark;

// Based on Ruffle's `avm1::globals::button` crate.

AVM1Button::AVM1Button(AVM1Activation& act, SWFMovie& _movie) : AVM1Button
(
	act.getGcCtx(),
	act.getPrototypes().button->proto,
	_movie
)
{
}

AVM1Button::AVM1Button
(
	GcContext& ctx,
	const _NGC<AVM1Object>& proto,
	SWFMovie& _movie
) : Button(_movie.getSys(), _movie), AVM1DisplayObject(ctx, proto, *this)
{
}

constexpr auto protoFlags =
(
	AVM1PropFlags::DontEnum |
	AVM1PropFlags::DontDelete |
	AVM1PropFlags::Version8
);

#define BUTTON_PROP_PROTO(name, funcName) \
	AVM1_PROPERTY_REF_TYPE_PROTO(Button, name, funcName, protoFlags)

#define o(func) AVM1Button::func

static constexpr auto protoDecls =
{
	// NOTE: `enabled` is defined in `AVM1DisplayObject`.
	AVM1Decl("useHandCursor", true),
	// NOTE: `getDepth()` is defined in `AVM1DisplayObject`.
	BUTTON_PROP_PROTO(blendMode, BlendMode),
	BUTTON_PROP_PROTO(cacheAsBitmap, CacheAsBitmap),
	// NOTE: `filters` is defined in `AVM1DisplayObject`.
	BUTTON_PROP_PROTO(scale9Grid, Scale9Grid),
	// NOTE: `tabEnabled` isn't a builtin property of `Button`.
	// NOTE: `tabIndex` is defined in `AVM1DisplayObject`.
};

#undef o
#undef BUTTON_PROP_PROTO

_GC<AVM1SystemClass> AVM1Button::createClass
(
	AVM1DeclContext& ctx,
	const _GC<AVM1Object>& superProto
)
{
	auto _class = ctx.makeEmptyClass(superProto);
	AVM1DisplayObject::defineInteractiveProto(ctx, _class->proto);

	ctx.definePropsOn(_class->proto, protoDecls);
	return _class;
}

BUTTON_GETTER_BODY(BlendMode)
{
	switch (_this.getBlendMode())
	{
		case BLENDMODE_LAYER: return "layer"; break;
		case BLENDMODE_MULTIPLY: return "multiply"; break;
		case BLENDMODE_SCREEN: return "screen"; break;
		case BLENDMODE_LIGHTEN: return "lighten"; break;
		case BLENDMODE_DARKEN: return "darken"; break;
		case BLENDMODE_DIFFERENCE: return "difference"; break;
		case BLENDMODE_ADD: return "add"; break;
		case BLENDMODE_SUBTRACT: return "subtract"; break;
		case BLENDMODE_INVERT: return "invert"; break;
		case BLENDMODE_ALPHA: return "alpha"; break;
		case BLENDMODE_ERASE: return "erase"; break;
		case BLENDMODE_OVERLAY: return "overlay"; break;
		case BLENDMODE_HARDLIGHT: return "hardlight"; break;
		default: return "normal"; break;
	}
}

BUTTON_SETTER_BODY(BlendMode)
{
	(void)value.toBlendMode().andThen([&](const auto& blendMode)
	{
		_this.setBlendMode(blendMode);
		return makeOptional(blendMode);
	}).orElse([&]
	{
		// Don't do anything, if `value` isn't a valid blend mode.
		LOG(LOG_ERROR, "setBlendMode(): Unknown blend mode " << value);
		return nullOpt;
	});
}

BUTTON_GETTER_BODY(CacheAsBitmap)
{
	return _this.getCachedBitmapPreference();
}

BUTTON_SETTER_BODY(CacheAsBitmap)
{
	_this.setCachedBitmapPreference(value.toBool(act.getSwfVersion()));
}

BUTTON_GETTER_BODY(Scale9Grid)
{
	const auto& scalingGrid = _this.getScalingGrid();
	return scalingGrid.isValid() ? AVM1MovieClip::makeRect
	(
		act,
		scalingGrid
	) : AVM1Value::undefinedVal;
}

BUTTON_SETTER_BODY(Scale9Grid)
{
	auto obj = value.as<AVM1Object>();
	if (obj.isNull())
	{
		_this.setScalingGrid(RectTwips());
		return;
	}

	_this.setScalingGrid(AVM1MovieClip::objectToRect
	(
		act,
		obj
	).valueOr(RectTwips()));
}
