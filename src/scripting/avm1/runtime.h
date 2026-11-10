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

#ifndef SCRIPTING_AVM1_RUNTIME_H
#define SCRIPTING_AVM1_RUNTIME_H 1

#include <functional>
#include <unordered_map>
#include <vector>

#include "backends/rng.h"
#include "forwards/scripting/flash/display/DisplayObject.h"
#include "forwards/swftypes.h"
#include "gc/ptr.h"
#include "scripting/avm1/object/display_object.h"
#include "scripting/avm1/prop_map.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "utils/timespec.h"

// Based on Ruffle's `avm1::runtime::Avm1`.

namespace lightspark
{

class tiny_string;
class AsBroadcasterFuncs;
class AVM1Activation;
class AVM1FunctionObject;
class AVM1Object;
class AVM1Scope;
class AVM1SystemPrototypes;
class AVM1Value;
class DisplayObject;
class GcContext;
class MovieClip;
template<typename T>
class Optional;

using DisplayObjectRef = std::reference_wrapper<DisplayObject>;

struct GlobalEnv
{
	using RegistryType = AVM1PropMap<_GC<AVM1FunctionObject>>;

	// The global scope.
	_GC<AVM1Scope> globalScope;

	// The system built-ins that're used internally to construct new
	// objects.
	AVM1SystemPrototypes prototypes;

	// Cached functions for `ASBroadcaster`.
	_GC<AsBroadcasterFuncs> broadcasterFuncs;

	// The mappings between symbol names, and constructors registered
	// with `Object.registerClass()`. This can be either case sensitive,
	// or insensitive.
	RegistryType ctorRegistry;

	GlobalEnv
	(
		GcContext& ctx,
		const AVM1SystemPrototypes& protos,
		const _GC<AVM1Global>& global,
		const _GC<AsBroadcasterFuncs>& bcastFuncs
	);

	GlobalEnv
	(
		GcContext& ctx,
		const CreateGlobalsType& tuple
	) : GlobalEnv
	(
		ctx,
		std::get<0>(tuple),
		std::get<1>(tuple),
		std::get<2>(tuple)
	) {}

	GlobalEnv(GcContext& ctx) : GlobalEnv(ctx, createGlobals(ctx)) {}
};

class AVM1Context
{
private:
	using RegistryType = GlobalEnv::RegistryType;
	using SysPrototypes = AVM1SystemPrototypes;
	using BcastFuncs = AsBroadcasterFuncs;

	SystemState* sys;
	GcContext& gcCtx;

	// The time when this context was created.
	TimeSpec startTime;

	// The total number of actions executed.
	size_t actionsExecuted;

	// The VM's RNG, used by `ActionRandomNumber`, `Math.random()`, and
	// `random()`.
	mutable AVMRng rng;

	// The version of Flash Player we're trying to mimic.
	uint8_t playerVersion;

	// The constant pool to use for new `Activation`s, from sources that
	// don't close over the pool they were defined with.
	std::vector<uint32_t> constPool;

	// The global environment.
	// NOTE: Because SWF 6, and 7+ use different case sensitivity rules,
	// Flash Player keeps 2 environments, one case sensitive, and the
	// other case insensitive.
	GlobalEnv envCaseSensitive;
	GlobalEnv envCaseInsensitive;

	// The `DisplayObject` property map.
	AVM1DisplayPropMap displayProps;

	// The operand stack (shared across functions).
	std::vector<AVM1Value> stack;

	// The register slots (also shared across functions).
	// NOTE: Functions defined with `ActionDefineFunction2` don't use
	// these slots.
	std::vector<AVM1Value> registers;

	// If a serious error occured, or the user requested it, the VM may
	// be halted.
	// This completely prevents anymore actions from running.
	bool halted;

	// Whether a `Mouse` listener's been registered.
	bool hasMouseListener;

	// The list of all `MovieClip`s, in execution order.
	MovieClip* clipExecList;

	// If `get{Bounds,Rect}()` is called on a `MovieClip` with invalid
	// bounds, and the target space is the same as the origin space, but
	// the target isn't the `MovieClip` itself, the call can either
	// return the default invalid bounds (all corners have `INT32_MAX`
	// twips), or a special invalid bounds (all corners have `INT32_MIN`
	// twips).
	//
	// This `bool` is used for this edge case. If `true`, the special
	// invalid bounds is returned, rather than teh default invalid bounds.
	//
	// This `bool` is set to `true`, if `get{Bounds,Rect}()` are called
	// on a `MovieClip` with either an `Activation`, or root movie SWF
	// version above 7. It's an internal state that changes irreversibly.
	// This means that the `getBounds()` result of a `MovieClip` can
	// change by calling `getBounds()` on a different `MovieClip`.
	//
	// There are more examples of this in Ruffle's
	// `movieclip_invalid_get_bounds_*` tests.
	bool useNewInvalidBounds;

	const GlobalEnv& getEnv(uint8_t swfVersion) const
	{
		bool hasCase = swfVersion > 6;
		return hasCase ? envCaseSensitive : envCaseInsensitive;
	}

	GlobalEnv& getEnv(uint8_t swfVersion)
	{
		bool hasCase = swfVersion > 6;
		return hasCase ? envCaseSensitive : envCaseInsensitive;
	}

	const RegistryType& getCtorRegistry(uint8_t swfVersion) const
	{
		return getEnv(swfVersion).ctorRegistry;
	}

	RegistryType& getCtorRegistry(uint8_t swfVersion)
	{
		return getEnv(swfVersion).ctorRegistry;
	}

	AVM1Context
	(
		SystemState* _sys,
		uint8_t _playerVersion,
		const CreateGlobalsType& tuple
	);
public:
	AVM1Context(SystemState* _sys, uint8_t _playerVersion);

	// Add a stack frame, that executes code in a timeline scope.
	//
	// This creates a new stack frame.
	static void runStackFrameForAction
	(
		MovieClip* activeClip,
		const tiny_string& name,
		const std::vector<uint8_t>& code
	);

	// Add a stack frame, that executes code in an initializer scope.
	//
	// This creates a new stack frame.
	static void runWithStackFrameForClip
	(
		MovieClip* activeClip,
		std::function<void(AVM1Activation&)> func
	);

	// Add a stack frame, that executes code in an initializer scope.
	//
	// This creates a new stack frame.
	static void runStackFrameForInitAction
	(
		MovieClip* activeClip,
		const std::vector<uint8_t>& code
	);

	// Add a stack frame, that executes code in a timeline scope, for an
	// object method, such as an event handler.
	//
	// This creates a new stack frame.
	static void runStackFrameForMethod
	(
		MovieClip* activeClip,
		AVM1Object* obj,
		const tiny_string& name,
		const std::vector<AVM1Value>& args
	);

	static void notifySystemListeners
	(
		MovieClip* activeClip,
		const tiny_string& broadcasterName,
		const tiny_string& method,
		const std::vector<AVM1Value>& args
	);

	SystemState* getSys() const { return sys; }
	GcContext& getGcCtx() { return gcCtx; }
	const TimeSpec& getStartTime() const { return startTime; }
	void setStartTime(const TimeSpec& time) { startTime = time; }
	size_t& getActionsExecuted() { return actionsExecuted; }
	AVMRng& getRng() const { return rng; }
	uint8_t getPlayerVersion() const { return playerVersion; }
	void setPlayerVersion(uint8_t version) { playerVersion = version; }

	// Returns `true` if the `Mouse` object has a registered listener.
	bool getHasMouseListener() const { return hasMouseListener; }

	// Halts the VM, preventing the execution of further actions.
	//
	// If the VM is currently evaluating an action, it'll continue until
	// the action realizes that it's been halted. If an immediate halt
	// is required, an exception must be thrown.
	//
	// This is usually used when a serious error, or infinite loop occurs.
	void halt();

	size_t stackSize() const { return stack.size(); }
	void clearStack() { stack.clear(); }
	void push(const AVM1Value& value) { stack.push_back(value); }
	AVM1Value pop();

	// Get a reference to `_global`.
	_GC<AVM1Object> getGlobal(uint8_t swfVersion) const;
	_GC<AVM1Object> getGlobal() const;

	AVM1Object* getGlobalPtr(uint8_t swfVersion) const
	{
		return getGlobal(swfVersion).getPtr();
	}

	AVM1Object* getGlobalPtr() const { return getGlobal().getPtr(); }

	// Get a reference to the global scope.
	const _GC<AVM1Scope>& getGlobalScope(uint8_t swfVersion) const
	{
		return getEnv(swfVersion).globalScope;
	}

	const _GC<AVM1Scope>& getGlobalScope() const;

	// Get the system built-in prototypes for this instance.
	const SysPrototypes& getPrototypes(uint8_t swfVersion) const
	{
		return getEnv(swfVersion).prototypes;
	}

	const SysPrototypes& getPrototypes() const;

	// Get the constant pool to use for new `Activation`s, from sources
	// that don't close over the pool they were defined with.
	const std::vector<uint32_t>& getConstPool() const { return constPool; }

	// Set the constant pool to use for new `Activation`s, from sources
	// that don't close over the pool they were defined with.
	void setConstPool(const std::vector<uint32_t>& pool) { constPool = pool; }

	const AVM1DisplayPropMap& getDisplayProps() const
	{
		return displayProps;
	}

	const _GC<BcastFuncs>& getBroadcasterFuncs(uint8_t swfVersion) const
	{
		return getEnv(swfVersion).broadcasterFuncs;
	}

	const BcastFuncs& getBroadcasterFuncs() const;

	Optional<const AVM1Value&> getReg(size_t idx) const;
	Optional<AVM1Value&> getReg(size_t idx);

	// Find all `DisplayObject`s with negative depth recursively.
	//
	// If an object is pending removal, due to being removed by a
	// `RemoveObject` tag on the previous frame, while it had an `unload`
	// event listener attached, AVM1 requires that the object be kept
	// around for an extra frame.
	//
	// This gets called at the start of each frame, in order to create a
	// list of objects that're to be removed.
	void findDisplayObjectsPendingRemoval
	(
		DisplayObject& obj,
		std::vector<DisplayObjectRef>& vec
	);

	// Remove all `DisplayObject`s that're pending removal.
	void removePending();

	// Run a singal frame.
	void runFrame();

	// Adds a `MovieClip` to the execution list.
	//
	// This should be called whenever a `MovieClip` is created, and
	// controls the execution order for AVM1 movies.
	void addToExecList(MovieClip& clip);

	_NGC<AVM1FunctionObject> getRegisteredCtor
	(
		uint8_t swfVersion,
		const tiny_string& symbol
	) const;

	void registerCtor
	(
		uint8_t swfVersion,
		const tiny_string& symbol,
		const _NGC<AVM1FunctionObject>& ctor
	);

	bool getUseNewInvalidBounds() const
	{
		return useNewInvalidBounds;
	}

	void activateUseNewInvalidBounds()
	{
		useNewInvalidBounds = true;
	}
};

}
#endif /* SCRIPTING_AVM1_RUNTIME_H */
