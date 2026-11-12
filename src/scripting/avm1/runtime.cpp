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
#include "display_object/Stage.h"
#include "display_object/MovieClip.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/exceptions.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/object.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/scope.h"
#include "scripting/avm1/toplevel/AsBroadcaster.h"
#include "scripting/avm1/value.h"
#include "swf.h"
#include "swftypes.h"
#include "tiny_string.h"
#include "utils/optional.h"

using namespace lightspark;

// Based on Ruffle's `avm1::runtime::Avm1`.

void rootExceptionHandler(AVM1Activation& activation)
{
	try
	{
		std::rethrow_exception(std::current_exception());
	}
	catch (AVM1Value& value)
	{
		auto msg = value.tryToString(activation).valueOr("undefined");
		activation.getSys()->trace(msg);

		// Don't halt execution on script thrown exceptions.
		return;
	}
	catch (ParseException& e)
	{
		LOG(LOG_ERROR, "AVM1: Failed to parse an SWF. Reason: " << e.cause);
	}
	catch (AVM1Exception& e)
	{
		LOG(LOG_ERROR, "AVM1: Non script exception thrown. Reason: " << e.getErrorMsg(activation));
	}
	catch (std::exception& e)
	{
		LOG(LOG_ERROR, "AVM1: std::exception thrown. Reason: " << e.what());
	}

	activation.getCtx().halt();
}

GlobalEnv::GlobalEnv
(
	GcContext& ctx,
	const AVM1SystemPrototypes& protos,
	const _GC<AVM1Global>& global,
	const _GC<AsBroadcasterFuncs>& bcastFuncs
) :
globalScope(NEW_GC_PTR(ctx, AVM1Scope(global))),
prototypes(protos),
broadcasterFuncs(bcastFuncs)
{
}

AVM1Context::AVM1Context(SystemState* _sys, uint8_t _playerVersion) :
sys(_sys),
gcCtx(_sys->avm1GcCtx),
startTime(_sys->now()),
actionsExecuted(0),
playerVersion(_playerVersion),
envCaseSensitive(gcCtx),
envCaseInsensitive(gcCtx),
halted(false),
hasMouseListener(false),
clipExecList(nullptr),
useNewInvalidBounds(false)
{
}

void AVM1Context::runStackFrameForAction
(
	MovieClip* activeClip,
	const tiny_string& name,
	const std::vector<uint8_t>& code
)
{
	using Identifier = AVM1Activation::Identifier;

	auto sys = activeClip->getSys();
	auto& ctx = sys->avm1Ctx;
	if (ctx.halted)
	{
		// We've been told to halt action execution.
		return;
	}

	auto& gcCtx = sys->avm1GcCtx;
	AVM1Activation childAct
	(
		ctx,
		Identifier(name),
		activeClip->getSwfVersion(),
		NEW_GC_PTR(gcCtx, AVM1Scope
		(
			gcCtx,
			ctx.getGlobalScope(),
			activeClip
		)),
		ctx.constPool,
		*activeClip
	);

	try
	{
		childAct.runActions(code);
	}
	catch (...)
	{
		rootExceptionHandler(childAct);
	}
}

void AVM1Context::runWithStackFrameForClip
(
	MovieClip* activeClip,
	std::function<void(AVM1Activation&)> func
)
{
	using Identifier = AVM1Activation::Identifier;

	auto sys = activeClip->getSys();
	auto& gcCtx = sys->avm1GcCtx;
	auto& ctx = sys->avm1Ctx;
	const auto& global = ctx.getGlobalScope();
	AVM1Activation activation
	(
		ctx,
		Identifier("Display Object"),
		activeClip->getSwfVersion(),
		NEW_GC_PTR(gcCtx, AVM1Scope(gcCtx, global, activeClip)),
		ctx.constPool,
		*activeClip
	);
	func(activation);
}

void AVM1Context::runStackFrameForInitAction
(
	MovieClip* activeClip,
	const std::vector<uint8_t>& code
)
{
	using Identifier = AVM1Activation::Identifier;

	auto sys = activeClip->getSys();
	auto& ctx = sys->avm1Ctx;
	if (ctx.halted)
	{
		// We've been told to halt action execution.
		return;
	}

	auto& gcCtx = sys->avm1GcCtx;
	AVM1Activation childAct
	(
		ctx,
		Identifier("Init"),
		activeClip->getSwfVersion(),
		NEW_GC_PTR(gcCtx, AVM1Scope
		(
			gcCtx,
			ctx.getGlobalScope(),
			activeClip
		)),
		ctx.constPool,
		*activeClip
	);

	try
	{
		childAct.runActions(code);
	}
	catch (std::exception& e)
	{
		rootExceptionHandler(childAct);
	}
}

void AVM1Context::runStackFrameForMethod
(
	MovieClip* activeClip,
	AVM1Object* obj,
	const tiny_string& name,
	const std::vector<AVM1Value>& args
)
{
	using Identifier = AVM1Activation::Identifier;

	auto sys = activeClip->getSys();
	auto& ctx = sys->avm1Ctx;
	if (ctx.halted)
	{
		// We've been told to halt action execution.
		return;
	}

	AVM1Activation activation(ctx, Identifier(name), activeClip);
	(void)obj->callMethod
	(
		activation,
		name,
		args,
		AVM1ExecutionReason::Special
	);
}

void AVM1Context::notifySystemListeners
(
	MovieClip* activeClip,
	const tiny_string& broadcasterName,
	const tiny_string& method,
	const std::vector<AVM1Value>& args
)
{
	using Identifier = AVM1Activation::Identifier;

	auto sys = activeClip->getSys();
	AVM1Activation act
	(
		sys->avm1Ctx,
		Identifier("System Listeners"),
		*activeClip
	);

	auto global = act.getCtx().getGlobal();
	bool hasListener = [&](const _GC<AVM1Object>& bcast)
	{
		try
		{
			return AsBroadcaster::broadcastImpl
			(
				act,
				bcast,
				args,
				method
			).toBool(act.getSwfVersion());
		}
		catch (...)
		{
			return false;
		}
	}(global->getProp(act, broadcasterName).toObject(act));

	if (broadcasterName == "Mouse")
		act.getCtx().hasMouseListener = hasListener;
}

void AVM1Context::halt()
{
	if (halted)
		return;

	halted = true;
	LOG(LOG_ERROR, "Ending action execution for this movie.");
}

AVM1Value AVM1Context::pop()
{
	if (stack.empty())
	{
		LOG(LOG_ERROR, "AVM1Context::pop: Stack underflow.");
		return AVM1Value::undefinedVal;
	}

	AVM1Value value = stack.back();
	stack.pop_back();
	return value;
}

_GC<AVM1Object> AVM1Context::getGlobal(uint8_t swfVersion) const
{
	return getGlobalScope(swfVersion)->getLocals();
}

_GC<AVM1Object> AVM1Context::getGlobal() const
{
	return getGlobal(sys->getSwfVersion());

}

const _GC<AVM1Scope>& AVM1Context::getGlobalScope() const
{
	return getGlobalScope(sys->getSwfVersion());
}

const AVM1SystemPrototypes& AVM1Context::getPrototypes() const
{
	return getPrototypes(sys->getSwfVersion());
}

const AsBroadcasterFuncs& AVM1Context::getBroadcasterFuncs() const
{
	return *getBroadcasterFuncs(sys->getSwfVersion());
}

Optional<const AVM1Value&> AVM1Context::getReg(size_t idx) const
{
	if (idx >= registers.size())
		return {};
	return registers[idx];
}

Optional<AVM1Value&> AVM1Context::getReg(size_t idx)
{
	if (idx >= registers.size())
		return {};
	return registers[idx];
}

void AVM1Context::findDisplayObjectsPendingRemoval
(
	DisplayObject& obj,
	std::vector<DisplayObjectRef>& vec
)
{
	auto parent = obj.as<DisplayObjectContainer>();
	if (parent == nullptr)
		return;

	auto dispList = parent->cloneDisplayList();
	for (DisplayObject& child : dispList)
	{
		if (child.isAVM1PendingRemoval())
			vec.emplace_back(child);
		findDisplayObjectsPendingRemoval(child, vec);
	}
}

void AVM1Context::removePending()
{
	std::vector<DisplayObjectRef> dispList;

	auto rootClip = sys->stage->getRoot();

	// Find all objects that need to be removed.
	if (rootClip != nullptr)
		findDisplayObjectsPendingRemoval(*rootClip, dispList);

	for (DisplayObject& child : dispList)
	{
		// Get the object's parent.
		auto parent = child.getParent();
		// Remove it.
		parent->removeChildDirectly(sys, child);
		// Update the pending removal state.
		parent->updatePendingRemovals();
	}
}

void AVM1Context::runFrame()
{
	// Remove any pending objects.
	removePending();

	// NOTE: AVM1 only executes the `Idle` phase, meaning all the work
	// that'd normally be done in phases is instead done all at once, in
	// the order that the SWF requests them.
	sys->setFramePhase(FramePhase::IDLE);

	// NOTE: AVM1's execution order is determined by the global execution
	// list, which is based on instantiation order.
	MovieClip* prevClip = nullptr;
	for (auto clip = clipExecList; clip != nullptr; clip = clip->getNextAVM1Clip())
	{
		if (!clip->isAVM1Removed())
		{
			clip->AVM1runFrame();
			prevClip = clip;
			continue;
		}

		auto nextClip = clip->getNextAVM1Clip();
		// Clean up any removed clips from this, or the previous frame.
		if (prevClip != nullptr)
			prevClip->setNextAVM1Clip(nextClip);
		else
			clipExecList = nextClip;
		clip->setNextAVM1Clip(nullptr);
	}

	// Fire any `onLoadInit` events, and remove any completed movie
	// loaders
	sys->loaderManager->clipOnLoad(sys->getActionQueue());

	sys->setFramePhase(FramePhase::IDLE);
}

void AVM1Context::addToExecList(MovieClip& clip)
{
	if (clip.getNextAVM1Clip() != nullptr)
		return;

	// NOTE: Adding while iterating is safe, as it doesn't modify any
	// active nodes.
	clip.setNextAVM1Clip(clipExecList);
	clipExecList = &clip;
}

_NGC<AVM1FunctionObject> AVM1Context::getRegisteredCtor
(
	uint8_t swfVersion,
	const tiny_string& symbol
) const
{
	bool hasCase = swfVersion > 6;
	const auto& ctorRegistry = getCtorRegistry(swfVersion);

	auto prop = ctorRegistry.getProp(symbol, hasCase);
	if (!prop.hasValue())
		return NullGc;
	return *prop;
}

void AVM1Context::registerCtor
(
	uint8_t swfVersion,
	const tiny_string& symbol,
	const _NGC<AVM1FunctionObject>& ctor
)
{
	bool hasCase = swfVersion > 6;
	auto& ctorRegistry = getCtorRegistry(swfVersion);

	if (!ctor.isNull())
		(void)ctorRegistry.insertProp(symbol, ctor, hasCase);
	else
		(void)ctorRegistry.removeProp(symbol, hasCase);
}
