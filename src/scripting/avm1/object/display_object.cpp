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

#include "display_object/DisplayObject.h"
#include "display_object/MovieClip.h"
#include "display_object/Stage.h"
#include "display_object/TextField.h"
#include "gc/context.h"
#include "gc/ptr.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/object/array.h"
#include "scripting/avm1/object/display_object.h"
#include "scripting/avm1/object/object.h"
#include "scripting/avm1/prop.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/scope.h"
#include "scripting/avm1/value.h"
#include "tiny_string.h"
#include "utils/optional.h"

using namespace lightspark;

// Based on Ruffle's `avm1::object::StageObject`.

const static AVM1DisplayPropMap dispPropMap;

Optional<AVM1Value> AVM1DisplayObject::getLocalProp
(
	AVM1Activation& act,
	const tiny_string& name,
	bool isSlashPath
) const
{
	bool caseSensitive = act.isCaseSensitive();

	// Property search order for `DisplayObject`s.
	// 1. Expandos (user defined properties on the underlying object).
	auto ret = AVM1Object::getLocalProp(act, name, isSlashPath);

	if (ret.hasValue())
		return ret;

	bool isInternalProp =
	(
		name.startsWith('_') &&
		!name.startsWith("__")
	);

	// 2. Path properties. i.e. `_root`, `_parent`, `_level<depth>`
	// (honours case sensitivity).
	if (isInternalProp)
		ret = resolvePathProp(act, name);

	if (ret.hasValue())
		return ret;

	// 3. Child `DisplayObject`s with the supplied instance name.
	auto cont = dispObj.as<DisplayObjectContainer>();
	auto child = cont != nullptr ? cont->getChildByName
	(
		name,
		caseSensitive
	) : nullptr;

	if (child != nullptr)
	{
		// NOTE: If the object can't be represented as an AVM1 object,
		// such as `Shape`, then any attempt to access it'll return the
		// parent instead.
		if (!isSlashPath && child->is<Shape>())
			return child->getParent()->toAVM1ValueOrUndef();
		return child->toAVM1ValueOrUndef();
	}

	// 4. Internal properties, such as `_x`, and `_y` (always case
	// insensitive).
	if (!isInternalProp)
		return {};

	return dispPropMap.getByName(name).transform([&](const auto& prop)
	{
		return makeOptional(prop.get(act, dispObj));
	});
}

// Notify all bound variables of a property change.
//
// This should be called every time a property is set on a `DisplayObject`.
static void notifyPropChange
(
	AVM1Activation& act,
	const DisplayObject& obj,
	const tiny_string& name,
	const AVM1Value& value
)
{
	bool hasCase = act.isCaseSensitive();
	auto bindings = obj.getAVM1VarBindings();
	if (bindings.empty())
		return;

	for (const auto& binding : bindings)
	{
		if (!binding.getVarName().equalsWithCase(name, hasCase))
			continue;
		binding.getTextField().setHtmlText(value.toString(act));
	}
}

void AVM1DisplayObject::setLocalProp
(
	AVM1Activation& activation,
	const tiny_string& name,
	const AVM1Value& value,
	const GcPtr<AVM1Object>& _this
)
{
	// If a `TextField` was bound to this property, update it's text.
	notifyPropChange(activation, dispObj, name, value);

	if (hasOwnProp(activation, name))
	{
		AVM1Object::setLocalProp(activation, name, value, _this);
		return;
	}

	(void)dispPropMap.getByName(name).andThen([&](const auto& prop)
	{
		// NOTE: Internal properties (such as `_x`, and `_y`) take
		// priority over properties in prototypes.
		prop.set(activation, dispObj, value);
		return makeOptionalRef(prop);
	}).orElse([&]
	{
		AVM1Object::setLocalProp(activation, name, value, _this);
		return nullOpt;
	});
}

// NOTE: `Object.hasOwnProperty()` doesn't return true for child
// `DisplayObject`s.
bool AVM1DisplayObject::hasProp
(
	AVM1Activation& act,
	const tiny_string& name
) const
{
	bool caseSensitive = act.isCaseSensitive();

	if (!dispObj.isAVM1Removed() && AVM1Object::hasProp(act, name))
		return true;

	bool isInternalProp = name.startsWith('_');
	if (isInternalProp && dispPropMap.getByName(name).hasValue())
		return true;

	auto cont = dispObj.as<DisplayObjectContainer>();
	if (cont != nullptr && cont->hasChildByName(name, caseSensitive))
		return true;

	return isInternalProp && resolvePathProp(act, name).hasValue();
}

AVM1Object::GetKeysType AVM1DisplayObject::getKeys
(
	AVM1Activation& activation,
	bool includeHidden
) const
{
	// NOTE: Keys from the underlying object are first in the list,
	// followed by child `DisplayObject`s, sorted by depth in decending
	// order.
	auto ret = AVM1Object::getKeys(activation, includeHidden);

	auto container = dispObj.as<DisplayObjectContainer>();
	if (container == nullptr)
		return ret;

	// NOTE: `SimpleButton`, and `MovieClip` children are included in the
	// list.
	container->forEachChild([&](const DisplayObject& child)
	{
		if (!child.is<InteractiveObject>())
			return;
		#ifdef USE_STRING_ID
		ret.insert(ret.begin(), child.getNameId());
		#else
		ret.insert(ret.begin(), child.getName());
		#endif
	});

	return ret;
}

#define o(func) AVM1DisplayObject::func

template<bool dontDelete = true>
constexpr auto protoFlags =
(
	AVM1PropFlags::DontEnum |
	AVM1PropFlags::DontDelete
);

template<>
constexpr auto protoFlags<false> = AVM1PropFlags::DontEnum;

static constexpr auto dispProtoDecls =
{
	AVM1_FUNCTION_PROTO(getDepth,
	(
		protoFlags<> |
		AVM1PropFlags::ReadOnly |
		AVM1PropFlags::Version6
	)),
	AVM1_PROPERTY_REF_TYPE_PROTO
	(
		DisplayObject,
		filters,
		Filters,
		protoFlags<> | AVM1PropFlags::Version8
	)
};

void AVM1DisplayObject::defineProto
(
	AVM1DeclContext& ctx,
	const GcPtr<AVM1Object>& superProto
)
{
	ctx.definePropsOn(superProto, dispProtoDecls);
}

template<bool isMovieClip>
static constexpr auto interactiveProtoDecls =
{
	AVM1Decl("enabled", true),
	// NOTE: `tabIndex` isn't enumerable in `MovieClip`, unlike `Button`,
	// and `TextField`.
	AVM1_PROPERTY_REF_TYPE_PROTO
	(
		InteractiveObject,
		tabIndex,
		TabIndex,
		(
			isMovieClip ?
			protoFlags<true> :
			AVM1PropFlags(0)
		) | AVM1PropFlags::Version6
	)
};

#undef o

void AVM1DisplayObject::defineInteractiveProto
(
	AVM1DeclContext& ctx,
	const GcPtr<AVM1Object>& superProto,
	bool isMovieClip
)
{
	const auto& protoDecls =
	(
		isMovieClip ?
		interactiveProtoDecls<true> :
		interactiveProtoDecls<false>
	);
	defineProto(ctx, superProto);
	ctx.definePropsOn(superProto, protoDecls);
}

AVM1_FUNCTION_BODY(AVM1DisplayObject, getDepth)
{
	auto dispObj = _this->as<DisplayObject>();
	if (dispObj == nullptr || act.getSwfVersion() < 6)
		return AVM1Value::undefinedVal;
	return number_t(dispObj->getDepth() - AVM1depthOffset);
}

AVM1_GETTER_REF_TYPE_BODY(DisplayObject, AVM1DisplayObject, Filters)
{
	const auto& filters = _this.getFilters();
	std::vector<AVM1Value> filterVals(filters.begin(), filters.end());

	return NEW_GC_PTR(act.getGcCtx(), AVM1Array(act, filterVals));
}

AVM1_SETTER_REF_TYPE_BODY(DisplayObject, AVM1DisplayObject, Filters)
{
	auto obj = value.as<AVM1Object>();
	if (obj.isNull())
	{
		_this.setFilters({});
		return;
	}

	auto keys = obj->getKeys(act, false);
	std::vector<Filter> filters;

	for (auto it = keys.rbegin(); it != keys.rend(); ++it)
	{
		auto filterObj = obj->getProp(act, *it).toObject(act);
		if (!filterObj->is<AVM1BitmapFilter>())
			continue;
		filter.push_back(filterObj->as<AVM1BitmapFilter>());
	}
	_this.setFilters(filters);
}

AVM1_GETTER_REF_TYPE_BODY(InteractiveObject, AVM1DisplayObject, TabIndex)
{
	auto tabIndex = _this.getTabIndex();
	if (tabIndex != -1)
		return number_t(tabIndex);
	return AVM1Value::undefinedVal;
}

AVM1_SETTER_REF_TYPE_BODY(InteractiveObject, AVM1DisplayObject, TabIndex)
{
	if (value.isNullOrUndefined())
		_this.setTabIndex(-1);
	if (!value.is<bool>() && !value.is<number_t>())
		_this.setTabIndex(INT32_MIN);

	auto idx = value.toNumber(act);
	// NOTE: Flash Player sets `tabIndex` to `INT32_MIN`, if the value
	// is too big to fit in an `int32_t`.
	if (idx < INT32_MIN && idx > INT32_MAX)
		idx = INT32_MIN;
	_this.setTabIndex(idx);
}

void AVM1DisplayObject::removeDisplayObject
(
	AVM1Activation&,
	DisplayObject& _this
)
{
	auto depth = _this.getDepth();

	// NOTE: This can only remove positive depths (when offset by the AVM
	// depth offset).
	// This usually prevents removing non dynamic clips, but it can be
	// bypassed with `swapDepths()`.
	if (depth < AVM1depthOffset || depth >= AVM1maxRemoveDepth)
		return;

	// Requires a parent to remove from.
	auto parent = _this.getAVM1Parent();
	if (parent == nullptr || !parent->is<MovieClip>())
		return;

	parent->as<MovieClip>()->removeChild(_this);
}

static int parseLevelId(const tiny_string& digits)
{
	bool isNegative = digits.startsWith('-');

	int levelID = 0;
	for (size_t i = isNegative; i < digits.numChars() && isdigit(digits[i]); ++i)
		levelID = (levelID * 10) + (digits[i] - '0');

	return isNegative ? -levelID : levelID;
}

Optional<AVM1Value> AVM1DisplayObject::resolvePathProp
(
	AVM1Activation& act,
	const tiny_string& name
) const
{
	const auto& undefVal = AVM1Value::undefinedVal;
	bool caseSensitive = act.isCaseSensitive();

	if (name.equalsWithCase("_root", caseSensitive))
		return act.getRootObject();
	else if (name.equalsWithCase("_parent", caseSensitive))
	{
		auto parent = dispObj.getParent();
		if (parent != nullptr)
			return AVM1Value(parent->toAVM1Object(act));
		return undefVal;
	}
	else if (name.equalsWithCase("_global", caseSensitive))
	{
		auto& ctx = act.getCtx();
		return AVM1Value(ctx.getGlobal(act.getSwfVersion()));
	}

	// Resolve level names (`_level<depth>`).
	auto prefix = name.substr(0, 6);
	bool isLevelName =
	(
		prefix.equalsWithCase("_level", caseSensitive) ||
		// NOTE: `_flash` is an alias for `_level`, which is a relic of
		// the earliest versions of Flash Player.
		prefix.equalsWithCase("_flash", caseSensitive)
	);

	if (!isLevelName)
		return {};

	auto level = act.getLevel(parseLevelId(name.substr
	(
		6,
		tiny_string::npos
	)));
	return level != nullptr ? level->toAVM1ValueOrUndef() : undefVal;
}

static Optional<number_t> propToNum
(
	AVM1Activation& act,
	const AVM1Value& val
)
{
	if (val.isNullOrUndefined())
		return {};

	auto ret = val.toNumber(act);
	if (!std::isfinite(ret))
		return {};
	return ret;
}

AVM1_DISP_GETTER_DECL(X)
{
	return _this.getX().toPx();
}

AVM1_DISP_SETTER_DECL(X)
{
	propToNum(act, value).andThen([&](const number_t& x)
	{
		_this.setX(Twips::fromPx(x));
		return makeOptional(x);
	});
}

AVM1_DISP_GETTER_DECL(Y)
{
	return _this.getY().toPx();
}

AVM1_DISP_SETTER_DECL(Y)
{
	propToNum(act, value).andThen([&](const number_t& y)
	{
		_this.setY(Twips::fromPx(y));
		return makeOptional(y);
	});
}

AVM1_DISP_GETTER_DECL(XScale)
{
	return _this.getScaleX() * 100.0;
}

AVM1_DISP_SETTER_DECL(XScale)
{
	propToNum(act, value).andThen([&](const number_t& scaleX)
	{
		_this.setScaleX(scaleX / 100.0);
		return makeOptional(scaleX);
	});
}

AVM1_DISP_GETTER_DECL(YScale)
{
	return _this.getScaleY() * 100.0;
}

AVM1_DISP_SETTER_DECL(YScale)
{
	propToNum(act, value).andThen([&](const number_t& scaleY)
	{
		_this.setScaleY(scaleY / 100.0);
		return makeOptional(scaleY);
	});
}

AVM1_DISP_GETTER_DECL(CurrentFrame)
{
	auto clip = _this.as<MovieClip>();
	if (clip == nullptr)
		return AVM1Value::undefinedVal;
	return number_t(clip->getCurrentFrame());
}

AVM1_DISP_GETTER_DECL(TotalFrames)
{
	auto clip = _this.as<MovieClip>();
	if (clip == nullptr)
		return AVM1Value::undefinedVal;
	return number_t(clip->getTotalFrames());
}

AVM1_DISP_GETTER_DECL(Alpha)
{
	return _this.getAlpha() * 100.0;
}

AVM1_DISP_SETTER_DECL(Alpha)
{
	propToNum(act, value).andThen([&](const number_t& alpha)
	{
		_this.setAlpha(alpha / 100.0);
		return makeOptional(alpha);
	});
}

AVM1_DISP_GETTER_DECL(Visible)
{
	return _this.isVisible();
}

AVM1_DISP_SETTER_DECL(Visible)
{
	// NOTE: Because this property dates back to SWF 4, it actually gets
	// converted to an integer.
	// `_visible = "false";` gets converted to `NaN`, and has no effect.
	propToNum(act, value).andThen([&](const number_t& visible)
	{
		_this.setVisible(visible != 0.0);
		return makeOptional(visible);
	});
}

AVM1_DISP_GETTER_DECL(Width)
{
	return _this.getWidth();
}

AVM1_DISP_SETTER_DECL(Width)
{
	propToNum(act, value).andThen([&](const number_t& width)
	{
		_this.setWidth(width);
		return makeOptional(width);
	});
}

AVM1_DISP_GETTER_DECL(Height)
{
	return _this.getHeight();
}

AVM1_DISP_SETTER_DECL(Height)
{
	propToNum(act, value).andThen([&](const number_t& height)
	{
		_this.setHeight(height);
		return makeOptional(height);
	});
}

AVM1_DISP_GETTER_DECL(Rotation)
{
	return _this.getRotation();
}

AVM1_DISP_SETTER_DECL(Rotation)
{
	propToNum(act, value).andThen([&](number_t degrees)
	{
		// Normalize into the range -180-180.
		degrees = std::fmod(degrees, 360);
		if (degrees < -180 || degrees > 180)
			degrees += degrees < -180 ? 360 : -360;
		_this.setRotation(degrees);
		return makeOptional(degrees);
	});
}

AVM1_DISP_GETTER_DECL(Target)
{
	return _this.getPath(false);
}

AVM1_DISP_GETTER_DECL(FramesLoaded)
{
	auto clip = _this.as<MovieClip>();
	if (clip == nullptr)
		return AVM1Value::undefinedVal;
	return number_t(std::min
	(
		clip->getFramesLoaded(),
		clip->getTotalFrames()
	));
}

AVM1_DISP_GETTER_DECL(Name)
{
	#ifdef USE_STRING_ID
	return _this.getNameId();
	#else
	return _this.getName();
	#endif
}

AVM1_DISP_SETTER_DECL(Name)
{
	#ifdef USE_STRING_ID
	auto name = value.toStringId(act);
	#else
	auto name = value.toString(act);
	#endif
	_this.setName(name);
}

AVM1_DISP_GETTER_DECL(DropTarget)
{
	auto getErrorVal = [&]() -> AVM1Value
	{
		if (act.getSwfVersion() < 6)
			return AVM1Value::undefinedVal;
		return "";
	};

	auto clip = _this.as<MovieClip>();
	if (clip == nullptr)
		return getErrorVal();

	auto target = clip->getDropTarget();
	if (target == nullptr)
		return getErrorVal();
	return target->getPath(false);
}

AVM1_DISP_GETTER_DECL(URL)
{
	auto clip = _this.as<MovieClip>();
	if (clip == nullptr)
		return "";
	return clip->getURL();
}

AVM1_DISP_GETTER_DECL(HighQuality)
{
	switch (act.getStage()->getQuality())
	{
		case Quality::Best: return number_t(2); break;
		case Quality::High: return number_t(1); break;
		default: return number_t(0); break;
	}
}

AVM1_DISP_SETTER_DECL(HighQuality)
{
	auto num = value.toNumber(act);
	if (std::isnan(num))
		return;
	// NOTE 0 = `Low`, 1 = `High`, 2 = `Best`, but with some odd rules
	// for non integer values.
	auto quality =
	(
		num > 1.5 ? Quality::Best :
		num != 0.0 ? Quality::High :
		Quality::Low
	);

	act.getStage()->setQuality(quality);
}

static bool refersToStageFocusRect
(
	AVM1Activation& act,
	const DisplayObject& _this
)
{
	return act.getSwfVersion() <= 5 ||
	(
		_this.getParent() != nullptr &&
		_this.getParent()->is<Stage>()
	);
}

AVM1_DISP_GETTER_DECL(FocusRect)
{
	if (refersToStageFocusRect(act, _this))
	{
		auto stageFocusRect = act.getStage()->getStageFocusRect();
		if (act.getSwfVersion() <= 5)
			return number_t(stageFocusRect);
		return stageFocusRect;
	}

	const auto& undefVal = AVM1Value::undefinedVal;

	return _this.tryAs<InteractiveObject>().andThen([&](const auto& obj)
	{
		return obj.getFocusRect();
	}).transformOr(undefVal, [&](bool focusRect) { return focusRect; });
}

AVM1_DISP_SETTER_DECL(FocusRect)
{
	if (refersToStageFocusRect(act, _this))
	{
		// `null`, and `undefined` are ignored.
		if (value.isNullOrUndefined())
			return;

		act.getStage()->setStageFocusRect
		(
			!value.is<AVM1Object>() &&
			value.toNumber(act) != 0
		);
		return;
	}

	auto obj = _this.as<InteractiveObject>();
	if (obj == nullptr)
		return;

	Optional<bool> focusRect;
	if (value.isNullOrUndefined())
		focusRect = value.toBool(act.getSwfVersion());
	obj->setFocusRect(focusRect);
}

AVM1_DISP_GETTER_DECL(SoundBufTime)
{
	return number_t(act.getSys()->static_SoundMixer_bufferTime);
}

AVM1_DISP_SETTER_DECL(SoundBufTime)
{
	LOG(LOG_NOT_IMPLEMENTED, "_soundbuftime is currently ignored.");
	auto num = value.toNumber(act);
	if (std::isnan(num))
		return;

	act.getSys()->static_SoundMixer_bufferTime = num;
}

AVM1_DISP_GETTER_DECL(Quality)
{
	switch (act.getStage()->getQuality())
	{
		case Quality::Low: return "LOW"; break;
		case Quality::High: return "HIGH"; break;
		case Quality::Best: return "BEST"; break;
		case Quality::High8x8:
		case Quality::High8x8Linear: return "8X8"; break;
		case Quality::High16x16:
		case Quality::High16x16Linear: return "16X16"; break;
		default: return AVM1Value::undefinedVal; break;
	}
}

AVM1_DISP_SETTER_DECL(Quality)
{
	Quality quality;
	auto str = value.toString(act);
        if (str.caselessEquals("low"))
		quality = Quality::Low;
        else if (str.caselessEquals("medium"))
		quality = Quality::Medium;
        else if (str.caselessEquals("high"))
		quality = Quality::High;
        else if (str.caselessEquals("best"))
		quality = Quality::Best;
        else if (str.caselessEquals("8x8"))
		quality = Quality::High8x8;
        else if (str.caselessEquals("8x8linear"))
		quality = Quality::High8x8Linear;
        else if (str.caselessEquals("16x16"))
		quality = Quality::High16x16;
        else if (str.caselessEquals("16x16linear"))
		quality = Quality::High16x16Linear;
	else
		return;

	act.getStage()->setQuality(quality);
}

AVM1_DISP_GETTER_DECL(XMouse)
{
	return _this.getLocalMousePos().x.toPx();
}

AVM1_DISP_GETTER_DECL(YMouse)
{
	return _this.getLocalMousePos().y.toPx();
}

AVM1DisplayPropMap::AVM1DisplayPropMap()
{
	// NOTE: The order is important.
	// It should match the SWF spec for `Action{G,S}etProperty`.
	#define PROP(name) AVM1DisplayProp(get##name, set##name)
	#define GETTER(name) AVM1DisplayProp(get##name)
	propMap.insertProp("_x", PROP(X), false);
	propMap.insertProp("_y", PROP(Y), false);
	propMap.insertProp("_xscale", PROP(XScale), false);
	propMap.insertProp("_yscale", PROP(YScale), false);
	propMap.insertProp("_currentframe", GETTER(CurrentFrame), false);
	propMap.insertProp("_totalframes", GETTER(TotalFrames), false);
	propMap.insertProp("_alpha", PROP(Alpha), false);
	propMap.insertProp("_visible", PROP(Visible), false);
	propMap.insertProp("_width", PROP(Width), false);
	propMap.insertProp("_height", PROP(Height), false);
	propMap.insertProp("_rotation", PROP(Rotation), false);
	propMap.insertProp("_target", GETTER(Target), false);
	propMap.insertProp("_framesloaded", GETTER(FramesLoaded), false);
	propMap.insertProp("_name", PROP(Name), false);
	propMap.insertProp("_droptarget", GETTER(DropTarget), false);
	propMap.insertProp("_url", GETTER(URL), false);
	propMap.insertProp("_highquality", PROP(HighQuality), false);
	propMap.insertProp("_focusrect", PROP(FocusRect), false);
	propMap.insertProp("_soundbuftime", PROP(SoundBufTime), false);
	propMap.insertProp("_quality", PROP(Quality), false);
	propMap.insertProp("_xmouse", GETTER(XMouse), false);
	propMap.insertProp("_ymouse", GETTER(YMouse), false);
	#undef PROP
	#undef GETTER
}
