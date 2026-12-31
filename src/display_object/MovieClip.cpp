/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2009-2013  Alessandro Pignotti (a.pignotti@sssup.it)
    Copyright (C) 2023-2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#include <algorithm>
#include <array>
#include <list>

#include "asobject.h"
#include "display_object/FrameContainer.h"
#include "display_object/MovieClip.h"
#include "display_object/RootMovieClip.h"
#include "display_object/Stage.h"
#include "gc/context.h"
#include "gc/ptr.h"
#include "parsing/tags.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/value.h"
#include "scripting/avm1/object/object.h"
#include "scripting/class.h"
#include "swf.h"
#include "swf_movie.h"
#include "tiny_string.h"
#include "utils/optional.h"

using namespace lightspark;

MovieClip::MovieClip
(
	SystemState* sys,
	SWFMovie& _movie,
	FrameContainer* f,
	DefineSpriteTag* _tag,
	LoaderInfo* _loaderInfo,
	Optional<const tiny_string&> name
) :
InteractiveObject(Type::MovieClip, sys, name),
DisplayObjectContainer(static_cast<DisplayObject&>(*this)),
TokenContainer(this),
movie(_movie),
tag(_tag),
loaderInfo(_loaderInfo),
hitTarget(nullptr),
hitArea(nullptr),
dropTarget(nullptr),
graphics(nullptr),
soundStream(nullptr),
soundStartFrame(-1),
streamingSound(false),
nextAVM1Clip(nullptr),
prevAVM1Clip(nullptr),
clipFlags(ClipFlags(0)),
totalFrames(f != nullptr ? f->getFramesLoaded() : 1),
lastFrameScriptExecuted(UINT32_MAX),
lastRatio(0),
hasMouse(false),
buttonMode(false),
avm2Enabled(true),
avm2UseHandCursor(true),
frameContainer(f),
actions(nullptr)
{
}

void MovieClip::refreshSurfaceState()
{
	if (graphics != nullptr)
		graphics->refreshSurfaceState();
}

IDrawable* MovieClip::invalidate(bool smoothing)
{
	auto trySetupChildrenList = [&](IDrawable* drawable)
	{
		if (drawable != nullptr)
			return drawable;

		Locker l(mutexDisplayList);
		drawable->getState()->setupChildrenList(dynamicDisplayList);
		return drawable;
	};

	auto ret = trySetupChildrenList(getFilterDrawable(smoothing));
	if (ret != nullptr)
		return ret;

	if (graphics == nullptr || !graphics->hasBounds())
		return DisplayObjectContainer::invalidate(smoothing);
	return trySetupChildrenList(graphics->invalidate
	(
		smoothing ?
		SMOOTH_MODE::SMOOTH_ANTIALIAS :
		SMOOTH_MODE::SMOOTH_NONE
	));
}

Optional<Rect<Twips>> MovieClip::tryBoundsRect(bool visibleOnly) const
{
	if (visibleOnly && !isVisible())
		return {};

	auto ret = DisplayObjectContainer::tryBoundsRect(visibleOnly);
	if (graphics == nullptr || !graphics->hasBounds())
		return ret;

	if (!ret.hasValue())
		return graphics->boundsRect();

	return graphics->boundsRect().andThen([&](const auto& rect)
	{
		return makeOptional(ret->_union(rect));
	});
}

Optional<Rect<Twips>> MovieClip::tryBoundsRectWithoutChildren(bool visibleOnly) const
{
	if (visibleOnly && !isVisible())
		return {};
	if (graphics == nullptr || !graphics->hasBounds())
		return {};
	return graphics->boundsRect();
}

void MovieClip::requestInvalidation(InvalidateQueue* q, bool forceTextureRefresh)
{
	if (graphics != nullptr && graphics->hasBounds())
	{
		requestInvalidationFilterParent(q);
		q->addToInvalidateQueue(this);
	}

	DisplayObjectContainer::requestInvalidation
	(
		q,
		forceTextureRefresh
	);
}

bool MovieClip::hitTestShapeChildren
(
	const Vector2Twips& point,
	const HitTestFlags& flags
)
{
	constexpr auto skipInvis = HitTestFlags::SkipInvisible;
	constexpr auto skipMask = HitTestFlags::SkipMask;

	Locker l(mutexDisplayList);
	ssize_t clipDepth = 0;
	for (auto& child : dynamicDisplayList)
	{
		bool pointInChild =
		(
			child.getClipDepth() <= 0 &&
			child.getDepth() >= clipDepth &&
			child.hitTestShape(point, flags)
		);

		if (pointInChild)
			return true;

		if (child.getClipDepth() <= 0)
			continue;

		clipDepth = !child.hitTestShape
		(
			point,
			skipMask | skipInvis
		) ? child.getClipDepth() ? 0;
	}
	return false;
}

bool MovieClip::hitTestShape
(
	const Vector2Twips& globalPoint,
	const Vector2Twips& localPoint,
	const HitTestFlags& flags
) const
{
	constexpr auto skipInvis = HitTestFlags::SkipInvisible;
	constexpr auto skipChildren = HitTestFlags::SkipChildren;
	constexpr auto skipMask = HitTestFlags::SkipMask;

	const bool _skipInvis = bool(flags & skipInvis);
	const bool _skipChildren = bool(flags & skipChildren);
	const bool _skipMask = bool(flags & skipMask);
	if (_skipInvis && !isVisible() && getMaskee() == nullptr)
		return false;
	if (_skipMask && getMaskee() != nullptr)
		return false;
	if (!boundsRectWithoutChildren(false).contains(localPoint))
		return false;

	auto localMtx = globalToLocalMatrix();
	if (std::isnan(localMtx.xx))
		return false;

	auto _hitTestShape = [&]
	(
		DisplayObject* obj,
		const HitTestFlags& _flags
	)
	{
		return obj != nullptr && obj->hitTestShape
		(
			globalPoint,
			localPoint * obj->getMatrix(),
			_flags
		);
	};

	if (!_hitTestShape(getMasker(), skipInvis))
		return false;

	if (!_skipChildren && hitTestShapeChildren(globalPoint, flags))
		return true;

	if (hitArea != nullptr)
		return _hitTestShape(hitArea, flags);

	return graphics != nullptr && graphics->hitTest
	(
		localPoint,
		localMtx
	);
}

InteractiveObject* MovieClip::AVM1getMouseTarget
(
	const Vector2Twips& globalPoint,
	const Vector2Twips& localPoint,
	bool requiresButtonMode
) const
{
	if (isAS3() || !isVisible())
		return nullptr;

	if (getMasker() != nullptr && !getMasker()->hitTestShape
	(
		globalPoint,
		localPoint * getMasker()->getMatrix(),
		HitTestFlags::SkipInvisible
	))
		return nullptr;

	auto flags = HitTestFlags::SkipInvisible;
	if (getMaskee() == nullptr)
		flags |= HitTestFlags::SkipMask;

	if
	(
		getMouseEnabled() &&
		boundsRectWithoutChildren(false).contains(localPoint) &&
		isButtonMode() &&
		hitTestShape(globalPoint, localPoint, flags)
	)
		return const_cast<MovieClip*>(this);

	Locker l(mutexDisplayList);
	const auto& list = dynamicDisplayList;
	ssize_t hitDepth = 0;
	InteractiveObject* ret = nullptr;
	for (auto it = list.rbegin(); it != list.rend(); ++it)
	{
		const auto& child = it->get();
		auto _clipDepth = child.getClipDepth();
		auto point = localPoint * child.getMatrix();
		if (_clipDepth > 0)
		{
			if (ret == nullptr || _clipDepth < hitDepth)
				continue;
			if (child.hitTestShape
			(
				globalPoint,
				point,
				HitTestFlags::MousePick
			))
				return ret;
			ret = nullptr;
			continue;
		}
		else if (ret != nullptr)
			continue;
		auto _child = child.as<InteractiveObject>();
		ret = _child != nullptr ? !child.isAS3() ? _child->AVM1getMouseTarget
		(
			globalPoint,
			point,
			requiresButtonMode
		) : _child->AVM2getMouseTarget
		(
			globalPoint,
			point,
			requiresButtonMode
		).getObj() :
		(
			!requiresButtonMode &&
			getMouseEnabled() &&
			child.hitTestShape(globalPoint, point, flags)
		) ? const_cast<MovieClip*>(this) : ret;

		if (ret != nullptr)
			hitDepth = child.getDepth();
	}

	if (ret != nullptr)
		return ret;
	if (requiresButtonMode || !getMouseEnabled())
		return nullptr;

	return graphics != nullptr && graphics->hitTest
	(
		localPoint,
		globalToLocalMatrix()
	) ? this : nullptr;
}
}

AVM2MouseTarget MovieClip::AVM2getMouseTarget
(
	const Vector2Twips& globalPoint,
	const Vector2Twips& localPoint,
	bool requiresButtonMode
) const
{
	using MouseTargetType = AVM2MouseTarget::Type;

	if (!isAS3() || !isVisible())
		return MouseTargetType::Miss;

	auto localMtx = globalToLocalMatrix();
	if (std::isnan(localMtx.xx))
		return MouseTargetType::Miss;
	if (getMasker() != nullptr && !getMasker()->hitTestShape
	(
		globalPoint,
		localPoint * getMasker()->getMatrix(),
		HitTestFlags(0)
	))
		return MouseTargetType::Miss;

	// Clips that mask other objects can't be hit.
	if (getMaskee() != nullptr)
		return MouseTargetType::Miss;

	auto flags = HitTestFlags::SkipInvisible;
	if (getMaskee() == nullptr)
		flags |= HitTestFlags::SkipMask;

	std::vector<std::tuple
	<
		DisplayObjectRef,
		size_t,
		size_t
	>> clipLayers;
	std::vector<DisplayObjectRef> objs;

	{

		Locker l(mutexDisplayList);
		for (const auto& child : dynamicDisplayList)
		{
			const auto& _child = child.get();
			if (_child.getClipDepth() <= 0)
				continue;
			// NOTE: We intentionally use `child.getDepth()` instead of
			// the position in the display list. This matches Flash
			// Player's behaviour. The child's `depth` comes from the
			// `PlaceObject` tag.
			clipLayers.emplace
			(
				clipLayers.begin(),
				child,
				_child.getDepth() + 1,
				_child.getClipDepth()
			);
		}

		const auto& list = dynamicDisplayList;
		for (auto it = list.rbegin(); it != list.rend(); ++it)
		{
			auto child = it->get().as<InteractiveObject>();
			if (child != nullptr)
				objs.emplace_back(*it);
		}

		for (auto it = list.rbegin(); it != list.rend(); ++it)
		{
			auto child = it->get().as<InteractiveObject>();
			if (child == nullptr)
				objs.emplace_back(*it);
		}
	}

	auto getMouseTarget = [&]
	(
		const DisplayObject& child,
		const Vector2Twips& childPoint
	) -> AVM2MouseTarget
	{
		auto _child = child.as<InteractiveObject>();
		if (_child != nullptr && child.isAS3())
		{
			return _child->AVM2getMouseTarget
			(
				globalPoint,
				childPoint,
				requiresButtonMode
			);
		}
		else if (_child != nullptr)
		{
			return _child->AVM1getMouseTarget
			(
				globalPoint,
				childPoint,
				requiresButtonMode
			);
		}

		if (!child.hitTestShape(globalPoint, childPoint, flags))
			return MouseTargetType::Miss;

		auto masker = child.getMasker();
		if (masker == nullptr || !masker->hitTestShape
		(
			globalPoint,
			localPoint * masker->getMatrix(),
			flags
		))
			return MouseTargetType::Miss;

		if (getMouseEnabled())
			return const_cast<MovieClip*>(this);
		return MouseTargetType::PropagateToParent;
	};

	Optional<AVM2MouseTarget> propagate;
	for (const DisplayObject& child : objs)
	{
		// Mask children aren't clickable.
		if (child.getClipDepth() > 0 || child.getMaskee() != nullptr)
			continue;

		auto point = localPoint * child.getMatrix();
		auto ret = getMouseTarget(child, point);
		for (const auto& tuple : clipLayers)
		{
			const auto& clip = std::get<0>(tuple).get();
			auto pair = std::make_pair
			(
				std::get<1>(tuple),
				std::get<2>(tuple)
			);

			// This clip layer no longer applies to the remaining
			// children (which all have a lower depth). This is one of
			// the rare cases where we actually use `child.getDepth()`
			// in AVM2. The child's `depth` is set from a `PlaceObject`
			// tag, and may be *greater* than it's position in the
			// display list.
			if (pair.first > child.getDepth())
				continue;
			if (child.getDepth() > pair.second)
				break;

			// If the clip layer applies to the current child, check if
			// the current child is masked by the clip. If the point
			// isn't within the masked region, then treat it as a miss.
			// We'll continue with the outer loop, since another child
			// might be hit.
			if (!clip.hitTestShape
			(
				globalPoint,
				localPoint * clip.getMatrix(),
				flags
			))
				ret = MouseTargetType::Miss;
			break;
		}

		switch (ret.getType())
		{
			case MouseTargetType::Hit:
				return ret.combineWithParent(*this);
			case MouseTargetType::PropagateToParent:
				propagate = ret;
				break;
			default: break;
		}
	}

	// A 'propagated' event from a child seems to have a lower priority
	// compared to everything else.
	if (propagate.hasValue())
		return propagate->combineWithParent(*this);

	if
	(
		!boundsRectWithoutChildren(false).contains(localPoint) ||
		graphics == nullptr ||
		!graphics->hitTest(localPoint, localMtx)
	)
		return MouseTargetType::Miss;

	if (getMouseEnabled())
		return const_cast<MovieClip*>(this);
	return MouseTargetType::PropagateToParent;
}

void MovieClip::resetToStart()
{
	if (soundStream != nullptr && getTagID() != UINT32_MAX)
		soundStream->reset();
}

void MovieClip::setSound(SoundInstance* sound, bool forStreaming)
{
	soundStream = sound;
	streamingSound = forStreaming;

	if (soundStream != nullptr)
		soundStream->transform = soundTransform;
}

void MovieClip::appendSound(Span<uint8_t> data, uint32_t frame)
{
	if (soundStream != nullptr)
		soundStream->appendStreamBlock(data);
	if (soundStartFrame == size_t(-1))
		soundStartFrame = frame;
}

void MovieClip::checkSound(uint32_t frame)
{
	if (!streamingSound || soundStartFrame != frame)
		return;

	if (soundStream != nullptr)
		soundStream->play();
}

void MovieClip::stopSound()
{
	if (soundStream != nullptr)
		soundStream->stop();
}

void MovieClip::markSoundFinished()
{
	if (soundStream != nullptr)
		soundStream->markFinished();
}

Graphics& MovieClip::getGraphics()
{

	// `graphics` probably isn't used that often, so create it here.
	if (graphics == nullptr)
		graphics = new Graphics(this);
	return *graphics;
}

void MovieClip::handleMouseCursor(bool rollover)
{
	hasMouse = rollover;
	getSys()->setMouseCursor
	(
		rollover &&
		buttonMode &&
		avm2UseHandCursor
	);
}

void MovieClip::addFrameScript(uint16_t frame, _NR<ASObject> func)
{
	auto it = frameScripts.find(frame);
	if (it != frameScripts.end())
		it->second->removeStoredMember();

	if (func.isNull())
	{
		frameScripts.erase(frame);
		return;
	}

	func->incRef();
	func->addStoredMember();
	frameScripts.emplace(frame, _MR(func));
}

void MovieClip::setPlaying()
{
	if (!state.stop_FP)
		return;

	state.stop_FP = false;
	if (!isAS3() && state.next_FP == state.FP)
	{
		if (state.FP == getFramesLoaded() - 1u)
			state.next_FP = 0;
		else
			state.next_FP++;
	}

	if (isOnStage() && isAS3())
		advanceFrame(true);
	else
		getSys()->stage->addHiddenObject(*this);
}
void MovieClip::setStopped()
{
	if (state.stop_FP)
		return;

	state.stop_FP = true;
	// if we reset state.next_FP when it was set explicitly, we get into an infinite loop (see ruffle test avm2/goto_framescript_queued)
	if (!state.explicit_FP)
		state.next_FP = state.FP;
}

void MovieClip::gotoFrame(uint16_t frame, bool stop)
{
	bool newFrame = state.FP != state.next_FP;

	if (!stop && !newFrame && !isAS3())
	{
		// for AVM1 gotoandplay if we are not switching to a new frame we just act like a normal "play"
		setPlaying();
		return;
	}

	state.next_FP = frame;
	state.explicit_FP = true;
	state.stop_FP = stop;

	if (newFrame && isAS3() && isExecutingFrameScript())
		state.gotoQueued = true;
	else if (newFrame)
		runGoto(true);
	else if (isAS3())
	{
		state.gotoQueued = false;
		getSys()->runInnerGotoFrame(*this);
	}
}

void MovieClip::runGoto(bool newFrame)
{
	if (!isAS3())
	{
		advanceFrame(false);
		return;
	}

	if (!newFrame)
	{
		if (!state.creatingframe)
			lastFrameScriptExecuted = UINT32_MAX;
		setSkipFrame(false);
		advanceFrame(false);
	}

	getSys()->runInnerGotoFrame(*this, removedFrameScripts);
}

void MovieClip::AVM1gotoFrameLabel
(
	const tiny_string& label,
	bool stop,
	bool switchPlayState
)
{
	auto dest = frameContainer->getFrameIdByLabel(label, "", state.FP);
	if (dest == FRAME_NOT_FOUND)
	{
		LOG
		(
			LOG_ERROR,
			"AVM1gotoFrameLabel: "
			"Couldn't find label " << label << " for clip: " <<
			toDebugString()
		);
		return;
	}
	AVM1gotoFrame(dest, stop, switchPlayState, true);
}

void MovieClip::AVM1gotoFrame
(
	uint16_t frame,
	bool stop,
	bool switchPlayState,
	bool advanceFrame
)
{
	state.next_FP = frame;
	state.explicit_FP = true;
	bool newframe = state.FP != frame;
	if (switchPlayState)
		state.stop_FP = stop;
	if (advanceFrame)
		runGoto(newframe);
}

void MovieClip::nextFrame()
{
	bool newFrame =
	(
		!hasFinishedLoading() ||
		state.FP != getFramesLoaded() - 1u
	);

	state.next_FP = !newFrame ? state.FP : state.FP + 1;
	state.explicit_FP = true;
	state.stop_FP = true;

	runGoto(newFrame);
}

void MovieClip::prevFrame()
{
	bool newFrame = state.FP != 0;

	state.next_FP = !newFrame ? state.FP : state.FP - 1;
	state.explicit_FP = true;
	state.stop_FP = true;

	runGoto(newFrame);
}

void MovieClip::nextScene()
{
	if (hasFinishedLoading() && state.FP == getFramesLoaded() - 1u)
		return;

	bool newFrame =
	(
		!hasFinishedLoading() ||
		state.FP != getFramesLoaded() - 1u
	);

	state.next_FP = frameContainer->nextScene(state.FP);
	state.explicit_FP = true;
	state.stop_FP = false;

	runGoto(newFrame);
}

void MovieClip::prevScene()
{
	if (hasFinishedLoading() && !state.FP)
		return;

	bool newFrame = state.FP != 0;
	state.next_FP = frameContainer->prevScene(state.FP);
	state.explicit_FP = true;
	state.stop_FP = false;

	runGoto(newFrame);
}

uint16_t MovieClip::getFramesLoaded() const
{
	if (frameContainer == nullptr)
		return 1;
	return std::min<size_t>(frameContainer->getFramesLoaded(), 1);
}

std::vector<Scene> MovieClip::getScenes() const
{
	if (frameContainer == nullptr)
		return {};
	return frameContainer->getScenes(totalFrames);
}

Optional<Scene> MovieClip::getCurrentScene() const
{
	if (frameContainer == nullptr)
		return {};
	return frameContainer->createCurrentScene(state.FP, totalFrames);
}

Optional<tiny_string> MovieClip::getCurrentFrameLabel() const
{
	if (frameContainer == nullptr)
		return {};
	return frameContainer->getCurrentFrameLabel(state.FP);
}

Optional<tiny_string> MovieClip::getCurrentLabel() const
{
	if (frameContainer == nullptr)
		return {};
	return frameContainer->getCurrentLabel(state.FP);
}

std::vector<tiny_string> MovieClip::getCurrentLabels() const
{
	if (frameContainer == nullptr)
		return {};
	return frameContainer->getCurrentLabels(state.FP);
}

uint32_t MovieClip::getTagID() const
{
	return tag != nullptr ? tag->getId() : UINT32_MAX;
}

size_t MovieClip::getTagSize() const
{
	return tag != nullptr ? tag->Header.getLength() : 0;
}

size_t MovieClip::getBytesTotal() const
{
	// Return the uncompressed SWF size for loaded SWFs.
	if (isRoot())
		return movie.getSize();
	// Otherwise, return the size of the clip's `DefineSprite` tag.
	return getTagSize();
}

size_t MovieClip::getBytesTotalCompressed() const
{
	auto compressedMovieSize = movie.getCompressedSize();
	if (isRoot())
		return compressedMovieSize;

	number_t movieSize = movie.getSize();
	number_t clipSize = getTagSize();
	return std::floor(clipSize * compressedMovieSize / movieSize);
}

size_t MovieClip::getBytesLoaded() const
{
	return movie.getBytesLoaded();
}

size_t MovieClip::getBytesLoadedCompressed() const
{
	if (!getBytesTotal())
		return 0;

	number_t bytesLoaded = getBytesLoaded();
	number_t compressedBytesTotal = getBytesTotalCompressed();
	number_t bytesTotal = getBytesTotal();
	return bytesLoaded * compressedBytesTotal / bytesTotal;
}

void MovieClip::afterTimelineCreation()
{
	lastRatio = getRatio();
	DisplayObjectContainer::afterTimelineCreation();
}

void MovieClip::afterTimelineDeletion(bool inskipping)
{
	getSys()->stage->removeAVM1MouseListener(*this);
	getSys()->stage->removeAVM1KeyListener(*this);
	DisplayObjectContainer::afterTimelineDeletion(inskipping);
}

bool MovieClip::AVM1HandleKeyboardEvent(KeyboardEvent *e)
{
	if (getSystemState()->stage->getAVM1FocusTarget() != this)
		return false;
	if (!e->defaultPrevented
		&& (e->getKeyCode() == AS3KEYCODE_TAB)
		&& (e->getKeyCode() == AS3KEYCODE_ESCAPE)
		)
		return false;
	if (this->actions)
	{
		for (auto it = actions->ClipActionRecords.begin(); it != actions->ClipActionRecords.end(); it++)
		{
			if(it->EventFlags.ClipEventKeyDown)
				ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
		}
	}
	Sprite::AVM1HandleKeyboardEvent(e);
	return false;
}

bool MovieClip::AVM1HandleKeyPressedEvent(KeyboardEvent *e)
{
	if (!e->defaultPrevented)
	{
		switch (e->getKeyCode())
		{
			case AS3KEYCODE_TAB :
				return false;
			case AS3KEYCODE_ESCAPE:
				return true;
			case AS3KEYCODE_ENTER:
				return this->isFocusable(false);
			default:
				break;
		}
	}
	if (this->actions)
	{
		for (auto it = actions->ClipActionRecords.begin(); it != actions->ClipActionRecords.end(); it++)
		{
			bool exec= false;
			if (it->EventFlags.ClipEventKeyPress)
			{
				switch (it->KeyCode)
				{
					case 1:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_LEFT;
						break;
					case 2:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_RIGHT;
						break;
					case 3:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_HOME;
						break;
					case 4:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_END;
						break;
					case 5:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_INSERT;
						break;
					case 6:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_DELETE;
						break;
					case 8:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_BACKSPACE;
						break;
					case 13:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_ENTER;
						break;
					case 14:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_UP;
						break;
					case 15:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_DOWN;
						break;
					case 16:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_PAGE_UP;
						break;
					case 17:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_PAGE_DOWN;
						break;
					case 18:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_TAB;
						break;
					case 19:
						exec = it->KeyCode == AS3KeyCode::AS3KEYCODE_ESCAPE;
						break;
					default:
						exec = it->KeyCode == e->getCharCode();
						break;
				}
			}
			if (exec)
			{
				ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
				return true;
			}
		}
	}
	return false;
}

bool MovieClip::AVM1HandleMouseEvent(EventDispatcher *dispatcher, MouseEvent *e)
{
	if (!this->isOnStage() || !this->enabled)
		return false;
	if (dispatcher->is<DisplayObject>())
	{
		DisplayObject* dispobj=nullptr;
		if (dispatcher == this)
			dispobj=this;
		else
		{
			number_t x,y,xg,yg;
			// TODO: Add overloads for Vector2f.
			dispatcher->as<DisplayObject>()->localToGlobal(e->localX*TWIPS_FACTOR,e->localY*TWIPS_FACTOR,xg,yg);
			this->globalToLocal(xg,yg,x,y);
			_NR<DisplayObject> d =hitTest(Vector2f(xg,yg), Vector2f(x,y), MOUSE_CLICK_HIT,true);
			dispobj = d.getPtr();
		}
		if (actions)
		{
			for (auto it = actions->ClipActionRecords.begin(); it != actions->ClipActionRecords.end(); it++)
			{
				// according to https://docstore.mik.ua/orelly/web2/action/ch10_09.htm
				// mouseUp/mouseDown/mouseMove events are sent to all MovieClips on the Stage
				if( (e->type == "mouseDown" && it->EventFlags.ClipEventMouseDown)
					|| (e->type == "mouseUp" && it->EventFlags.ClipEventMouseUp)
					|| (e->type == "mouseMove" && it->EventFlags.ClipEventMouseMove)
					)
				{
					ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
				}
				if (this->dragged && it->EventFlags.ClipEventRelease && e->type == "mouseUp")
				{
					ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
				}
				else if( dispobj &&
					((e->type == "mouseUp" && it->EventFlags.ClipEventRelease && !this->dragged)
					|| (e->type == "mouseDown" && it->EventFlags.ClipEventPress)
					|| (e->type == "rollOver" && it->EventFlags.ClipEventRollOver)
					|| (e->type == "rollOut" && it->EventFlags.ClipEventRollOut)
					|| (e->type == "releaseOutside" && it->EventFlags.ClipEventReleaseOutside)
					))
				{
					ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
				}
			}
		}

		if (getSystemState()->stage->getAVM1FocusTarget() == this
			&& dispatcher != this
			&& (e->type == "mouseMove" || e->type == "mouseOver")
			)
			getSystemState()->stage->setFocusTarget(asAtomHandler::nullAtom,false,true);

		AVM1HandleMouseEventStandard(dispobj,e);
	}
	return false;
}

void MovieClip::AVM1HandleEvent(EventDispatcher *dispatcher, Event* e)
{
	if (this->actions && hasAVM1LoadEvent)
	{
		DisplayObject* p = this;
		while (p && p != dispatcher)
			p = p->getParent();
		if (p == dispatcher)
		{
			for (auto it = actions->ClipActionRecords.begin(); it != actions->ClipActionRecords.end(); it++)
			{
				if (it->EventFlags.ClipEventLoad && e->type == "complete")
				{
					ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
					AVM1removeOneEventListener();
				}
			}
		}
	}
	if (this->loaderInfo && dispatcher == this->loaderInfo && this->loaderInfo->getContent()==this)
	{
		if (this->actions)
		{
			for (auto it = actions->ClipActionRecords.begin(); it != actions->ClipActionRecords.end(); it++)
			{
				if (it->EventFlags.ClipEventUnload && e->type == "unload")
				{
					ACTIONRECORD::executeActions(this,this->AVM1getCurrentFrameContext(),it->actions,it->startactionpos);
				}
			}
		}
		if (e->type == "unload")
		{
			if (!this->is<DisplayObject>() || this->is<MovieClip>())
			{
				asAtom func=asAtomHandler::invalidAtom;
				multiname m(nullptr);
				m.name_type=multiname::NAME_STRING;
				m.isAttribute = false;
				asAtom ret=asAtomHandler::invalidAtom;
				asAtom obj = asAtomHandler::fromObject(this);
				ASWorker* wrk = getInstanceWorker();
				m.name_s_id=BUILTIN_STRINGS::STRING_ONUNLOAD;
				AVM1getVariableByMultiname(func,m,GET_VARIABLE_OPTION::NONE,wrk);
				if (asAtomHandler::is<AVM1Function>(func))
					asAtomHandler::as<AVM1Function>(func)->call(&ret,&obj,nullptr,0);
				ASATOM_DECREF(func);
			}
		}
	}
}

void MovieClip::AVM1AfterAdvance()
{
	if (!state.frameadvanced)
		return;
	state.frameadvanced=false;
	state.last_FP=state.FP;
	state.explicit_FP=false;
}

void MovieClip::setupActions(const CLIPACTIONS& clipActions)
{
	actions = &clipActions;

	bool hasMouseEvents =
	(
		clipActions.AllEventFlags.ClipEventMouseDown ||
		clipActions.AllEventFlags.ClipEventMouseMove ||
		clipActions.AllEventFlags.ClipEventRollOver ||
		clipActions.AllEventFlags.ClipEventRollOut ||
		clipActions.AllEventFlags.ClipEventPress ||
		clipActions.AllEventFlags.ClipEventMouseUp
	);

	bool hasKeyEvents =
	(
		clipActions.AllEventFlags.ClipEventKeyDown ||
		clipActions.AllEventFlags.ClipEventKeyUp ||
		clipActions.AllEventFlags.ClipEventKeyPress
	);

	bool hasLoadEvents =
	(
		clipActions.AllEventFlags.ClipEventLoad ||
		clipActions.AllEventFlags.ClipEventUnload
	);

	auto stage = getSys()->stage;
	if (hasMouseEvents)
	{
		setMouseEnabled(true);
		stage->addAVM1MouseListener(*this);
	}

	if (hasKeyEvents)
		stage->addAVM1KeyListener(*this);

	auto obj = tryToAVM1Object();
	if (obj.isNull())
		return;

	if (hasLoadEvents)
	{
		setHasAVM1LoadEvent(true);
		stage->addAVM1EventListener(_MGC(obj));
	}

	if (clipActions.AllEventFlags.ClipEventEnterFrame)
		stage->addAVM1EventListener(obj);
}

void MovieClip::forEachFrameAction
(
	uint16_t frame,
	std::function<void(Span<uint8_t>)> func
)
{
	if (frameContainer == nullptr)
		return;
	auto frameActions = frameContainer->getFrameActions(frame);
	for (const auto& _actions : frameActions)
		func(makeSpan(_actions));
}

tiny_string MovieClip::toDebugString() const
{
	std::stringstream s;
	s << DisplayObject::toDebugString() << ' ';
	if (graphics != nullptr && graphics->hasBounds())
		s << "hasgraphics ";

	s << "state=" << state.last_FP << '/' <<
	state.FP << '/' << state.next_FP;
	if (state.stop_FP)
		s << " stopped";
	return s.str();
}

void MovieClip::AVM1unloadMovie()
{
	avm1Unload();
	moveToUnloadedState();
}

/* Go through the hierarchy and add all
 * legacy objects which are new in the current
 * frame top-down. At the same time, call their
 * constructors in reverse order (bottom-up).
 * This is called in vm's thread context */
void MovieClip::declareFrame(bool implicit)
{
	if (state.frameadvanced && (implicit || isAS3()))
		return;
	/* Go through the list of frames.
	 * If our next_FP is after our current,
	 * we construct all frames from current
	 * to next_FP.
	 * If our next_FP is before our current,
	 * we purge all objects on the 0th frame
	 * and then construct all frames from
	 * the 0th to the next_FP.
	 * We also will run the constructor on objects that got placed and deleted
	 * before state.FP (which may get us an segfault).
	 *
	 */
	if ((int)state.FP < state.last_FP)
	{
		purgeChildren(implicit);
		resetToStart();
	}

	auto obj = toASObject();
	//Declared traits must exists before legacy objects are added
	if (!obj.isNull() && obj->getClass() != nullptr)
		obj->getClass()->setupDeclaredTraits(obj.getPtr());
	bool wasInitialized = isInitialized();
	if (!isAS3() && !state.frameadvanced && !isInitialized())
		AVM1runFrame();

	bool newFrame = (int)state.FP != state.last_FP;
	if (newFrame)
		frameContainer->declareFrame(*this);
	if (!isAS3() && !state.frameadvanced && wasInitialized)
		AVM1runFrame();
	if (newFrame)
		state.frameadvanced = true;

	// remove all legacy objects that have not been handled in the PlaceObject/RemoveObject tags
	removeChildrenMarkedForDeletion();
	if (!isAS3())
		return;
	DisplayObjectContainer::declareFrame(implicit);
}

void MovieClip::AVM1runFrame()
{
	if (isAS3())
		return;

	if (!isInitialized())
	{
		handleEvent(ClipEvent::Load);
		setInitialized();
	}
	else
		handleEvent(ClipEvent::EnterFrame);

	if (state.creatingframe)
		return;

	if (frameContainer == nullptr)
		frameContainer = new FrameContainer();
	if (!state.stop_FP)
		advanceFrame(true);

	if (getSys()->getFramePhase() != FramePhase::ADVANCE_FRAME)
		initFrame();
}

void MovieClip::initFrame()
{
	if (!isAS3())
		return;
	if (!isInitialized() && !state.stop_FP && state.last_FP == -1)
	{
		// ensure frame is advanced in first tick after construction
		state.next_FP = 1;
	}
	/* Set last_FP to reflect the frame that we have initialized currently.
	 * This must be set before the constructor of this MovieClip is run,
	 * or it will call initFrame(). */
	state.last_FP = state.FP;

	/* call our own constructor, if necassary */
	DisplayObjectContainer::initFrame();
	state.creatingframe = false;
}

void MovieClip::executeFrameScript()
{
	if (!isAS3() || toASObject().isNull())
		return;
	state.explicit_FP = false;
	uint32_t f = frameScripts.count(state.FP) ? state.FP : UINT32_MAX;
	bool runFrameScript = 
	(
		f != UINT32_MAX &&
		!isMarkedForTimelineDeletion() &&
		!isExecutingFrameScript() &&
		lastFrameScriptExecuted != f &&
		frameScripts.find(f) != frameScripts.end()
	);

	if (runFrameScript)
	{
		lastFrameScriptExecuted = f;
		setExecutingFrameScript(true);

		auto wrk = toASObject()->getInstanceWorker();
		auto obj = toASAtomOrNull();
		auto frameScript = frameScripts.at(f);
		auto frameScriptVal = asAtomHandler::fromObject
		(
			frameScript.getPtr()
		);

		auto v = asAtomHandler::invalidAtom;
		try
		{
			asAtomHandler::callFunction
			(
				frameScriptVal,
				wrk,
				v,
				obj,
				nullptr,
				0,
				false
			);
		}
		catch (ASObject*& e)
		{
			setStopped();
			ASATOM_DECREF(v);
			setExecutingFrameScript(false);
			throw;
		}
		ASATOM_DECREF(v);
		setExecutingFrameScript(false);
	}

	if (state.gotoQueued)
	{
		state.gotoQueued = false;
		runGoto(true);
	}
	DisplayObjectContainer::executeFrameScript();
}

void MovieClip::checkRatio(uint16_t ratio, bool inskipping)
{
	// according to http://wahlers.com.br/claus/blog/hacking-swf-2-placeobject-and-ratio/
	// if the ratio value is different from the previous ratio value for this MovieClip, this clip is resetted to frame 0
	if (ratio != 0 && ratio != lastRatio && !state.stop_FP)
		state.next_FP = 0;
	lastRatio = ratio;
}


void MovieClip::enterFrame(bool implicit)
{
	auto list = cloneDisplayList();
	for (auto it = list.rbegin(); it != list.rend(); ++it)
	{
		auto& child = it->get();
		child.setSkipFrame
		(
			getSkipFrame() ||
			child.getSkipFrame()
		);
		child.enterFrame(implicit);
	}

	if (getSkipFrame())
	{
		setSkipFrame(false);
		return;
	}

	if (isAS3() && !state.stop_FP)
	{
		state.inEnterFrame = true;
		advanceFrame(implicit);
		state.inEnterFrame = false;
	}
}

/* Update state.last_FP. If enough frames
 * are available, set state.FP to state.next_FP.
 * This is run in vm's thread context.
 */
void MovieClip::advanceFrame(bool implicit)
{
	bool hasAdvanced =
	(
		implicit &&
		!getSys()->mainClip->isAS3() &&
		state.frameadvanced &&
		state.last_FP == -1
	);

	if (hasAdvanced)
		return; // frame was already advanced after construction
	if (frameContainer == nullptr)
		frameContainer = new FrameContainer();
	if (state.last_FP != -1)
		state.advancedByTick = true;
	checkSound(state.next_FP);
	if (state.frameadvanced)
	{
		// frame was advanced more than once in one EnterFrame event, so initFrame was not called
		// set last_FP to the FP set by previous advanceFrame
		state.last_FP = state.FP;
	}
	if (isAS3() || getSys()->mainClip->isAS3())
		state.frameadvanced = false;
	state.creatingframe = true;
	/* A MovieClip can only have frames if
	 * 1a. It is a RootMovieClip
	 * 1b. or it is a DefineSpriteTag
	 * 2. and is exported as a subclass of MovieClip (see bindedTo)
	 */
	bool canHaveFrames = [&]
	{
		if (!isRoot() && tag == nullptr)
			return false;
		if (!isAS3())
			return true;
		auto obj = toASObject();
		if (obj.isNull())
			return false;

		auto movieClipClass = Class<ASMovieClip>::getClass(getSys());
		return obj->getClass()->isSubClass(movieClipClass);
	}();

	if (!canHaveFrames)
	{
		if (int(state.FP) >= state.last_FP && !state.inEnterFrame && implicit) // no need to advance frame if we are moving backwards in the timline, as the timeline will be rebuild anyway
			DisplayObjectContainer::advanceFrame(true);
		declareFrame(implicit);
		return;
	}

	//If we have not yet loaded enough frames delay advancement
	if (state.next_FP >= getFramesLoaded())
	{
		if (!hasFinishedLoading())
			return;

		if (getFramesLoaded() > 1)
		{
			LOG
			(
				LOG_ERROR,
				"state.next_FP >= getFramesLoaded:" <<
				state.next_FP << ' ' <<
				getFramesLoaded() << ' ' <<
				toDebugString() << ' ' <<
				getTagID()
			);
		}
		state.next_FP = state.FP;
	}

	if (state.next_FP != state.FP)
	{
		if (!isExecutingFrameScript())
			lastFrameScriptExecuted = UINT32_MAX;
		state.FP = state.next_FP;
	}

	if (implicit && !state.stop_FP && getFramesLoaded() > 0)
	{
		state.next_FP =
		(
			hasFinishedLoading() ?
			state.FP == getFramesLoaded() - 1u ? 0 :
			imin(state.FP + 1, getFramesLoaded() - 1) :
			state.FP + 1
		);
	}
	// ensure the legacy objects of the current frame are created
	if (int(state.FP) >= state.last_FP && !state.inEnterFrame && implicit) // no need to advance frame if we are moving backwards in the timeline, as the timeline will be rebuild anyway
		DisplayObjectContainer::advanceFrame(true);

	declareFrame(implicit);
	// setting state.frameadvanced ensures that the frame is not declared multiple times
	// if it was set by an actionscript command.
	state.frameadvanced = true;
	setMarkedForTimelineDeletion(false);
}

void MovieClip::AVM1handleConstruction
(
	_NGC<AVM1Object> initObj,
	const VMCreator& createdBy,
	bool runFrame
)
{
	auto obj = tryToAVM1Object();
	if (isAS3() || getInAVM1Attachment() || obj.isNull())
		return;
	if (obj->isConstructed() && runFrame)
	{
		AVM1runFrame();
		AVM1Context::runWithStackFrameForClip(this, AVM1VarBinding::bindVars);
		return;
	}

	auto ctor = AVM1getClassCtor();
	if (ctor != nullptr && createdBy != VMCreator::Movie)
	{
		AVM1Activation act(getSys()->avm1Ctx, "[Construct]", this);
		auto protoVal = protoVal = ctor->getPropNoThrow(act, "prototype");
		if (!protoVal.hasValue())
			return;

		obj->setProto(protoVal->toObject(act));

		if (runFrame)
			AVM1runFrame();

		if (initObj.isNull())
		{
			ctor->constructInplace(act, obj, {});
			return;
		}

		auto keys = initObj->getKeys(act, false);
		for (auto it = keys.rbegin(); it != keys.rend(); ++it)
		{
			auto val = initObj->getPropNoThrow(act, key);
			if (!val.hasValue())
				continue;
			obj->setProp(act, key, *val);
		}

		ctor->constructInplace(act, obj, {});
		return;
	}

	if (runFrame)
		AVM1runFrame();

	if (!initObj.isNull())
	{
		auto keys = initObj->getKeys(act, false);
		for (auto it = keys.rbegin(); it != keys.rend(); ++it)
		{
			auto val = initObj->getPropNoThrow(act, key);
			if (!val.hasValue())
				continue;
			obj->setProp(act, key, *val);
		}
	}

	bool hasClipEvents = actions != nullptr &&
	(
		actions->AllEventFlags.ClipEventConstruct ||
		actions->AllEventFlags.ClipEventInitialize
	);

	if (!hasClipEvents)
	{
		getSys()->pushAction(this, ConstructAction(ctor, {}));
		AVM1Context::runWithStackFrameForClip(this, AVM1VarBinding::bindVars);
		return;
	}

	std::vector<Span<const uint8_t>> events;
	for (const auto& record : actions->ClipActionRecords)
	{
		auto _actions = makeSpan(record.actions);
		if (record.EventFlags.ClipEventInitialize)
			getSys()->pushAction(this, InitAction(_actions));
		if (record.EventFlags.ClipEventConstruct)
			events.push_back(_actions);
	}

	getSys()->pushAction(this, ConstructAction(ctor, events));
	AVM1Context::runWithStackFrameForClip(this, AVM1VarBinding::bindVars);
}

void MovieClip::constructionComplete(bool _explicit)
{
	if (!isAS3())
		return;
	DisplayObjectContainer::constructionComplete
	(
		_explicit,
		forInitAction
	);

	/* If this object was 'new'ed from AS code, the first
	 * frame has not been initalized yet, so init the frame
	 * now */
	if (frameContainer == nullptr)
		frameContainer = new FrameContainer();
}

void MovieClip::beforeConstruction(bool _explicit)
{
	if (!isAS3())
		return;
	if (state.last_FP == -1)
	{
		if (frameContainer == nullptr)
			frameContainer = new FrameContainer();
		advanceFrame(true);
	}
	DisplayObjectContainer::beforeConstruction(_explicit);
}

void MovieClip::afterConstruction(bool _explicit)
{
	if (!isAS3())
		return;
	auto obj = toASObject();
	if (!obj.isNull())
		obj->setConstructorCallComplete();
	DisplayObjectContainer::afterConstruction(_explicit);
}

uint32_t MovieClip::getFrameCount()
{
	if (frameContainer == nullptr)
		return 0;
	return frameContainer->getFramesSize();
}
