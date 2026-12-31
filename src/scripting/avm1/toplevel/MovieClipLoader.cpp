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

#include "backends/request.h"
#include "display_object/DisplayObject.h"
#include "display_object/MovieClip.h"
#include "display_object/Loader.h"
#include "gc/context.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/movieclip_ref.h"
#include "scripting/avm1/object/array.h"
#include "scripting/avm1/object/display_object.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/toplevel/AsBroadcaster.h"
#include "scripting/avm1/toplevel/MovieClipLoader.h"
#include "swf.h"
#include "swf_movie.h"
#include "tiny_string.h"

using namespace lightspark;

// Based on Ruffle's `avm1::globals::movie_clip_loader` crate.

constexpr auto protoFlags =
(
	AVM1PropFlags::DontEnum |
	AVM1PropFlags::DontDelete
);

#define o(func) AVM1MovieClipLoader::func

static constexpr auto protoDecls =
{
	AVM1_FUNCTION_PROTO(loadClip, protoFlags),
	AVM1_FUNCTION_PROTO(unloadClip, protoFlags),
	AVM1_FUNCTION_PROTO(getProgress, protoFlags)
};

#undef o

AVM1MovieClipLoader::AVM1MovieClipLoader(AVM1Activation& act) : AVM1Object
(
	act.getGcCtx(),
	act.getPrototypes().object->proto
)
{
}

GcPtr<AVM1SystemClass> AVM1MovieClipLoader::createClass
(
	AVM1DeclContext& ctx,
	const GcPtr<AVM1Object>& superProto,
	const GcPtr<AsBroadcasterFuncs>& bcastFuncs,
	const GcPtr<AVM1Object>& arrayProto
)
{
	auto _class = ctx.makeClass(ctor, superProto);
	ctx.definePropsOn(_class->proto, protoDecls);
	bcastFuncs->init(ctx.getGcCtx(), _class->proto, arrayProto);
	return _class;
}

AVM1_FUNCTION_BODY(AVM1MovieClipLoader, ctor)
{
	_this->defineValue("_listeners", NEW_GC_PTR
	(
		act.getGcCtx(),
		AVM1Array(act, { AVM1Value(_this) })
	), AVM1PropFlags::DontEnum);
	return AVM1Value::undefinedVal;
}

static std::pair<bool, DisplayObject*> getTarget
(
	AVM1Activation& act,
	const AVM1Value& target
)
{
	bool isValid = true;
	auto ret = target.visit(makeVisitor
	(
		#ifdef USE_STRING_ID
		[&](uint32_t)
		#else
		[&](const tiny_string&)
		#endif
		{
			return act.resolveTargetClip
			(
				act.getTargetOrRootClip(),
				target,
				true
			);
		},
		[&](number_t levelID)
		{
			// NOTE: Levels are rounded down.
			// TODO: What happens with negative levels?
			return &act.getOrCreateLevel(levelID);
		},
		[&](const _GC<AVM1Object>& obj)
		{
			return obj->as<DisplayObject>();
		},
		[&](const _GC<AVM1MovieClipRef>&)
		{
			return target.toObject(act)->as<DisplayObject>();
		},
		[&](const auto&) -> DisplayObject*
		{
			isValid = false;
			return nullptr;
		}
	));
	return std::make_pair(isValid, ret);
}

AVM1_FUNCTION_BODY(AVM1MovieClipLoader, loadClip)
{
	if (args.size() < 2)
		return AVM1Value::undefinedVal;

	if (!args[0].is<tiny_string>())
		return false;

	tiny_string url;
	AVM1Value targetVal;
	AVM1_ARG_UNPACK(url)(targetVal);

	auto target = getTarget(act, targetVal).second;
	if (target == nullptr)
		return false;

	auto targetObj = target->tryToAVM1DispObj();
	if (targetObj.isNull())
		return false;

	auto sys = act.getSys();
	auto& gcCtx = act.getGcCtx();
	sys->loaderManager->addLoader(Request(url), AVM1LoaderData
	(
		act,
		NEW_GC_PTR(gcCtx, AVM1MovieClipRef(act, targetObj)),
		_this
	));
	return true;
}

AVM1_FUNCTION_BODY(AVM1MovieClipLoader, unloadClip)
{
	if (args.size() < 1)
		return AVM1Value::undefinedVal;

	auto target = getTarget(act, args[0]).second;
	if (target == nullptr)
		return false;

	// TODO: Figure out what the correct behaviour is. If `target` isn't
	// a `MovieClip`, does Flash Player also wait an extra frame before
	// calling `AVM1unload()`? Is `AVM1unloadMovie()` the correct function
	// to call?
	auto clip = target->as<MovieClip>();
	if (clip != nullptr)
		clip->AVM1unloadMovie();
	else
		target->avm1Unload();
	return true;
}

AVM1_FUNCTION_BODY(AVM1MovieClipLoader, getProgress)
{
	if (args.size() < 1)
		return AVM1Value::undefinedVal;

	bool isValid;
	DisplayObject* target;
	std::tie(isValid, target) = getTarget(act, args[0]);
	if (!isValid)
		return AVM1Value::undefinedVal;

	auto ret = NEW_GC_PTR(act.getGcCtx(), AVM1Object(act.getGcCtx()));

	if (target == nullptr)
		return ret;

	auto pair = target->tryAs<MovieClip>().andThen([&](const auto& clip)
	{
		return makeOptional(std::make_pair
		(
			clip.getBytesLoaded(),
			clip.getBytesTotal()
		));
	// TODO: Figure out what `bytes{Loaded,Total}` are, if `target` isn't
	// a `MovieClip`. For now, just set both to the size of the loaded
	// file.
	}).valueOr(std::make_pair
	(
		target->getMovie().getSize(),
		target->getMovie().getSize()
	));

	ret->defineValue("bytesLoaded", number_t(pair.first), AVM1PropFlags(0));
	ret->defineValue("bytesTotal", number_t(pair.second), AVM1PropFlags(0));
	return ret;
}
