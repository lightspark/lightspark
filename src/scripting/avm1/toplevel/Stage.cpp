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

#include "display_object/DisplayObject.h"
#include "display_object/Stage.h"
#include "gc/context.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/toplevel/AsBroadcaster.h"
#include "scripting/avm1/toplevel/Stage.h"
#include "swf.h"
#include "tiny_string.h"

using namespace lightspark;

// Based on Ruffle's `avm1::globals::stage` crate.

#define o(func) AVM1Stage::func

static constexpr auto objDecls =
{
	AVM1_PROPERTY_PROTO(align, Align),
	AVM1_GETTER_PROTO(height, Height),
	AVM1_PROPERTY_PROTO(scaleMode, ScaleMode),
	AVM1_PROPERTY_PROTO(displayState, DisplayState),
	AVM1_PROPERTY_OPT_PROTO(showMenu, ShowMenu),
	AVM1_GETTER_PROTO(width, Width)
};

#undef o

AVM1Stage::AVM1Stage
(
	AVM1DeclContext& ctx,
	const GcPtr<AsBroadcasterFuncs>& bcastFuncs,
	const GcPtr<AVM1Object>& arrayProto
) : AVM1Object(ctx.getGcCtx(), ctx.getObjectProto())
{
	auto _this = _MGC(this);
	bcastFuncs->init(ctx.getGcCtx(), _this, arrayProto);
	ctx.definePropsOn(_this, objDecls);
}

AVM1_GETTER_BODY(AVM1Stage, Align)
{
	const auto& align = act.getSys()->stage->getAlign();
	std::string str;

	// Match the string values returned by Flash Player.
	// It's actually possible for `align` to return a bogus value, like
	// "LTRB", which acts the same as "TL" (since top left alignment
	// takes priority).
	// NOTE: The string order is different between AVM1, and AVM2!
	if (bool(align & StageAlign::Left))
		str.push_back('L');
	if (bool(align & StageAlign::Top))
		str.push_back('T');
	if (bool(align & StageAlign::Right))
		str.push_back('R');
	if (bool(align & StageAlign::Bottom))
		str.push_back('B');
	return tiny_string(str);
}

AVM1_SETTER_BODY(AVM1Stage, Align)
{
	auto align = StageAlign(0);
	auto str = value.toString(act);
	if (str.empty())
		return;

	if (str.startsWith("bottom"))
	{
		str = str.stripPrefix("bottom");
		align = StageAlign::Bottom;
	}
	else if (str.startsWith("top"))
	{
		str = str.stripPrefix("top");
		align = StageAlign::Top;
	}

	if (bool(align) && !str.startsWith('_'))
	{
		act.getSys()->stage->setAlign(align);
		return;
	}

	str = str.stripPrefix('_');

	if (str == "left")
		align |= StageAlign::Left;
	else if (str == "right")
		align |= StageAlign::Right;

	act.getSys()->stage->setAlign(align);
}

AVM1_GETTER_BODY(AVM1Stage, Height)
{
	return number_t(act.getSys()->stage->internalGetHeight());
}

AVM1_GETTER_BODY(AVM1Stage, ScaleMode)
{
	switch (act.getSys()->stage->getScaleMode())
	{
		case StageScale::ExactFit: return "exactFit"; break;
		case StageScale::ShowAll: return "showAll"; break;
		case StageScale::NoBorder: return "noBorder"; break;
		case StageScale::NoScale: return "noScale"; break;
		default: return AVM1Value::undefinedVal; break;
	}
}

AVM1_SETTER_BODY(AVM1Stage, ScaleMode)
{
	auto stage = act.getSys()->stage;
	auto scaleModeStr = value.toString(act);

	if (scaleModeStr.caselessEquals("exactFit"))
		stage->setScaleMode(StageScale::ExactFit);
	else if (scaleModeStr.caselessEquals("noBorder"))
		stage->setScaleMode(StageScale::NoBorder);
	else if (scaleModeStr.caselessEquals("noScale"))
		stage->setScaleMode(StageScale::NoScale);
	else
		stage->setScaleMode(StageScale::ShowAll);
}

AVM1_GETTER_BODY(AVM1Stage, DisplayState)
{
	if (act.getSys()->stage->isFullscreen())
		return "fullScreen";
	return "normal";
}

AVM1_SETTER_BODY(AVM1Stage, DisplayState)
{
	auto stage = act.getSys()->stage;
	auto dispStateStr = value.toString(act);

	if (dispStateStr.caselessEquals("fullScreen"))
		stage->setDisplayState(StageDisplayState::FullScreen);
	else if (dispStateStr.caselessEquals("normal"))
		stage->setDisplayState(StageDisplayState::Normal);
}

AVM1_GETTER_BODY(AVM1Stage, ShowMenu)
{
	return act.getSys()->stage->getShowMenu();
}

AVM1_SETTER_OPT_BODY(AVM1Stage, ShowMenu)
{
	auto stage = act.getSys()->stage;
	stage->setShowMenu(value.transformOr(true, [&](const auto& val)
	{
		return val.toBool(act.getSwfVersion());
	}));
}

AVM1_GETTER_BODY(AVM1Stage, Width)
{
	return number_t(act.getSys()->stage->internalGetWidth());
}
