/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2012-2013  Alessandro Pignotti (a.pignotti@sssup.it)
    Copyright (C) 2023-2024, 2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#ifndef DISPLAY_OBJECT_STAGE_H
#define DISPLAY_OBJECT_STAGE_H 1

#include <cstddef>
#include <cstdint>
#include <unordered_set>
#include <vector>

#include "backends/graphics.h"
#include "display_object/DisplayObjectContainer.h"
#include "display_object/InteractiveObject.h"
#include "gc/context.h"
#include "gc/ptr.h"
#include "gc/root.h"
#include "smartrefs.h"
#include "swftypes.h"
#include "utils/optional.h"
#include "utils/span.h"

// Based on Ruffle's `display_object::Stage`.

namespace lightspark
{

class tiny_string;
class ASObject;
class AVM1Array;
class AVM1Object;
class AVM1Value;
class Event;
class LoaderInfo;
class MovieClip;
class NativeWindow;
class Stage3D;
class SWFMovie;
class RenderContext;
class RootMovieClip;

enum class StageDisplayState
{
	Normal,
	FullScreen,
	FullScreenInteractive,
};

enum class StageAlign : uint8_t
{
	Top = 1 << 0,
	Bottom = 1 << 1,
	Left = 1 << 2,
	Right = 1 << 3,
};

enum class StageScale
{
	ExactFit,
	NoBorder,
	NoScale,
	ShowAll,
};

enum class Quality
{
	Low,
	Medium,
	High,
	Best,
	High8x8,
	High8x8Linear,
	High16x16,
	High16x16Linear,
};

struct RefHash
{
	size_t operator()(const DisplayObject& ref) const
	{
		return std::hash<const DisplayObject*>{}(&ref);
	}
};

struct RefEqual
{
	bool operator()(const DisplayObject& a, const DisplayObject& b) const
	{
		return &a == &b;
	}
};

class Stage :
public InteractiveObject,
public DisplayObjectContainer,
public GcRoot
{
	template<typename T>
	using RefWrapper = std::reference_wrapper<T>;
	using DisplayObjectRef = RefWrapper<DisplayObject>;
public:
	Vector2 getStageSize() const;
	uint32_t internalGetHeight() const { return getStageSize().y; }
	uint32_t internalGetWidth() const { return getStageSize().x; }
private:
	SWFMovie& movie;
	LoaderInfo* loaderInfo;
	GcContext gcCtx;

	Mutex avm1ListenerMutex;
	Mutex avm1ClipMutex;
	Mutex avm1ScriptMutex;
	// Keyboard focus object is accessed from the VM thread (AS
	// code) and the input thread and is protected focusSpinlock
	Mutex focusSpinlock;
	InteractiveObject* focus;
	InteractiveObject* avm1Focus;
	RootMovieClip* root;
	std::list<DisplayObjectRef> hiddenObjects;
	std::vector<DisplayObjectRef> avm1KeyListeners;
	std::vector<DisplayObjectRef> avm1MouseListeners;
	std::vector<std::pair<_GC<AVM1Object>, size_t>> avm1EventListeners;
	std::vector<_GC<AVM1Object>> avm1ResizeListeners;
	// double linked list of AVM1 MovieClips currently on Stage that have scripts to execute
	// this is needed to execute the scripts in the correct order
	MovieClip* firstAVM1Clip;
	MovieClip* lastAVM1Clip;
	std::list<AVM1scriptToExecute> avm1ScriptsToExecute;
	bool hasAVM1Clips;
	void executeAVM1Scripts(bool implicit);
	Mutex DisplayObjectRemovedMutex;
	std::unordered_set
	<
		DisplayObjectRef,
		RefHash,
		RefEqual
	> removedDisplayObjects;

	Optional<RGB> backgroundColor;
	StageScale scaleMode;
	ACQUIRE_RELEASE_FLAG(invalidated);
	StageAlign align;
	Optional<bool> colorCorrection;
	StageDisplayState displayState;
	RectF fullScreenSourceRect;
	bool showDefaultContextMenu;
	Quality quality;
	bool hqDownScaling;
	bool stageFocusRect;
	bool allowsFullScreen;
	std::vector<_R<Stage3D>> stage3Ds;
	RectF softKeyboardRect;
	number_t contentsScaleFactor;
	_NR<NativeWindow> nativeWindow;

	static bool isFullscreenState(const StageDisplayState& state)
	{
		return
		(
			state == StageDisplayState::FullScreen &&
			state == StageDisplayState::FullScreenInteractive
		);
	}
public:
	Stage
	(
		SystemState* sys,
		SWFMovie& _movie,
		Optional<const tiny_string&> name = {}
	);

	void markReachableResources() override;
	void render(RenderContext& ctx, const MATRIX* startMatrix);
	void forceInvalidation();
	bool renderStage3D();
	void AVM1RootClipAdded() { hasAVM1Clips = true; }
	bool isFocusable(bool fromMouse) override { return false; }
	InteractiveObject& getFocusTarget();
	InteractiveObject* getAVM1FocusTarget();
	void setTabFocusTarget(bool next);
	bool setFocusTarget
	(
		InteractiveObject* obj,
		bool setFromMouse,
		bool preventAVM1Events = false
	);

	void checkResetFocusTarget(InteractiveObject& removedTarget);
	void addHiddenObject(DisplayObject& obj);
	void removeHiddenObject(DisplayObject& obj);
	void forEachHiddenObject
	(
		std::function<void(DisplayObject&)> callback,
		bool allowInvalid = false
	);

	void cleanupDeadHiddenObjects();
	void prepareForRemoval(DisplayObject& d);
	void cleanupRemovedDisplayObjects();
	void enterFrame(bool implicit) override;
	void advanceFrame(bool implicit) override;
	void initFrame() override;
	void executeFrameScript() override;
	DisplayObject* getRoot() { return tryGetChildAt(0); }
	MovieClip* getRootClip();
	const SWFMovie& getMovie() const override { return movie; }
	SWFMovie& getMovie() override { return movie; }
	LoaderInfo* getLoaderInfo() const override { return loaderInfo; }
	void setLoaderInfo(LoaderInfo* info) { loaderInfo = info; }
	GcContext& getGcCtx() { return gcCtx; }

	bool isFullscreen() const
	{
		return isFullscreenState(displayState);
	}

	Optional<const RGB&> getBackgroundColor() const
	{
		return backgroundColor.asRef();
	}

	void setBackgroundColor(const Optional<RGB>& color)
	{
		backgroundColor = color;
	}

	const StageScale& getScaleMode() const { return scaleMode; }
	void setScaleMode(const StageScale& mode);
	bool getInvalidated() const { return ACQUIRE_READ(invalidated); }
	void setInvalidated(bool flag)
	{
		RELEASE_WRITE(invalidated, flag);
	}

	const StageAlign& getAlign() const { return align; }
	void setAlign(const StageAlign& _align);
	Optional<bool> getColorCorrection() const
	{
		return colorCorrection;
	}

	void setColorCorrection(const Optional<bool> flag)
	{
		colorCorrection = flag;
	}

	const StageDisplayState& getDisplayState() const
	{
		return displayState;
	}

	void toggleDisplayState();
	void setDisplayState(const StageDisplayState& state);
	const RectF& getFullScreenSourceRect() const
	{
		return fullScreenSourceRect;
	}

	void setFullScreenSourceRect(const RectF& rect)
	{
		fullScreenSourceRect = rect;
	}

	bool getShowDefaultContextMenu() const
	{
		return showDefaultContextMenu;
	}

	void setShowDefaultContextMenu(bool flag)
	{
		showDefaultContextMenu = flag;
	}

	const Quality& getQuality() const { return quality; }
	void setQuality(const Quality& _quality);
	bool useHighQualityDownScaling() const { return hqDownScaling; }
	void setHighQualityDownScaling(bool flag) { hqDownScaling = flag; }
	bool getStageFocusRect() const { return stageFocusRect; }
	void setStageFocusRect(bool flag) { stageFocusRect = flag; }
	bool getAllowsFullScreen() const { return allowsFullScreen; }
	void setAllowsFullScreen(bool flag) { allowsFullScreen = flag; }
	Span<const _R<Stage3D>> getStage3Ds() const;
	Span<_R<Stage3D>> getStage3Ds();
	const RectF& getSoftKeyboardRect() const
	{
		return softKeyboardRect;
	}

	void setSoftKeyboardRect(const RectF& rect)
	{
		softKeyboardRect = rect;
	}

	number_t getContentsScaleFactor() const
	{
		return contentsScaleFactor;
	}

	void setContentsScaleFactor(number_t scale)
	{
		contentsScaleFactor = scale;
	}

	_NR<NativeWindow> getNativeWindow() const;
	void setNativeWindow(_NR<NativeWindow> window);
	
	void AVM1HandleEvent(EventDispatcher *dispatcher, Event* e) override;
	bool addAVM1KeyListener(DisplayObject& obj);
	bool removeAVM1KeyListener(DisplayObject& obj);
	std::vector<DisplayObjectRef> getAVM1KeyListeners();
	bool addAVM1MouseListener(DisplayObject& obj);
	bool removeAVM1MouseListener(DisplayObject& obj);
	std::vector<DisplayObjectRef> getAVM1MouseListeners();
	void addAVM1EventListener(_GC<AVM1Object> obj);
	void removeAVM1EventListener(_GC<AVM1Object> obj);
	void addAVM1ResizeListener(_GC<AVM1Object> obj);
	bool removeAVM1ResizeListener(_GC<AVM1Object> obj);
	void addAVM1Clip(MovieClip& obj);
	void removeAVM1Clip(MovieClip& obj);
	void AVM1AddScriptToExecute(AVM1scriptToExecute& script);
	void AVM1SetLevelRoot(int32_t level, RootMovieClip& root);
	void AVM1removeLevelRoot(int32_t level);
	RootMovieClip* AVM1getLevelRoot(int32_t level);
	void AVM1RemoveAllListeners();
};

}
#endif /* DISPLAY_OBJECT_STAGE_H */
