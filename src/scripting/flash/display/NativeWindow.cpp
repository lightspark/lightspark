/**************************************************************************
    Lightspark, a free flash player implementation

	Copyright (C) 2026  Ludger Krämer <dbluelle@onlinehome.de>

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

#include "NativeWindow.h"
#include "scripting/toplevel/Number.h"
#include "scripting/flash/geom/Rectangle.h"
#include "scripting/flash/display/Stage.h"
#include "scripting/class.h"
#include "scripting/argconv.h"
#include "platforms/engineutils.h"
#include "abc.h"

using namespace lightspark;

NativeWindow::NativeWindow(ASWorker* wrk, Class_base* c)
	:EventDispatcher(wrk,c)
	,window(nullptr)
	,width(0)
	,height(0)
	,x(0)
	,y(0)
	,closed(false)
	,minSize(asAtomHandler::nullAtom)
	,maxSize(asAtomHandler::nullAtom)
	,systemChrome(BUILTIN_STRINGS::EMPTY)
{
	subtype = SUBTYPE_NATIVEWINDOW;
}

void NativeWindow::finalize()
{
	ASATOM_REMOVESTOREDMEMBER(minSize);
	minSize = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(maxSize);
	maxSize = asAtomHandler::nullAtom;
	bounds.reset();
	EventDispatcher::finalize();
}

bool NativeWindow::destruct()
{
	window=nullptr;
	width=0;
	height=0;
	x=0;
	y=0;
	closed=false;
	systemChrome=BUILTIN_STRINGS::EMPTY;
	ASATOM_REMOVESTOREDMEMBER(minSize);
	minSize = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(maxSize);
	maxSize = asAtomHandler::nullAtom;
	bounds.reset();
	return EventDispatcher::destruct();
}

void NativeWindow::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	EventDispatcher::prepareShutdown();
	if (bounds)
		bounds->prepareShutdown();
	ASATOM_PREPARESHUTDOWN(minSize);
	ASATOM_PREPARESHUTDOWN(maxSize);
}

bool NativeWindow::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = EventDispatcher::countCylicMemberReferences(gcstate);
	ASObject* o = asAtomHandler::getObject(minSize);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(maxSize);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	if (bounds)
		ret = bounds->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}

void NativeWindow::sinit(Class_base* c)
{
	CLASS_SETUP(c, EventDispatcher, _constructor, CLASS_SEALED);
	c->isReusable=true;
	REGISTER_GETTER_SETTER_RESULTTYPE(c,width,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,height,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,x,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,y,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,bounds,Rectangle);
	REGISTER_GETTER_RESULTTYPE(c,closed,Boolean);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,minSize,Point);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,maxSize,Point);
	REGISTER_GETTER_RESULTTYPE(c,systemChrome,ASString);
	c->setDeclaredMethodByQName("startMove","",c->getSystemState()->getBuiltinFunction(startMove,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("active","",c->getSystemState()->getBuiltinFunction(get_active,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("visible","",c->getSystemState()->getBuiltinFunction(get_visible,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("visible","",c->getSystemState()->getBuiltinFunction(set_visible,1),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("alwaysInFront","",c->getSystemState()->getBuiltinFunction(get_alwaysInFront,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("alwaysInFront","",c->getSystemState()->getBuiltinFunction(set_alwaysInFront,1),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("activate","",c->getSystemState()->getBuiltinFunction(activate,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
}
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(NativeWindow,x)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(NativeWindow,y)
ASFUNCTIONBODY_GETTER(NativeWindow,closed)
ASFUNCTIONBODY_GETTER_SETTER_ATOM_SUBTYPE(NativeWindow,minSize,SUBTYPE_POINT)
ASFUNCTIONBODY_GETTER_SETTER_ATOM_SUBTYPE(NativeWindow,maxSize,SUBTYPE_POINT)
ASFUNCTIONBODY_GETTER_STRINGID(NativeWindow,systemChrome)

ASFUNCTIONBODY_ATOM(NativeWindow,_constructor)
{
	LOG(LOG_NOT_IMPLEMENTED,"class NativeWindow is a stub");
	EventDispatcher::_constructor(ret,wrk,obj, nullptr, 0);
}

ASFUNCTIONBODY_ATOM(NativeWindow,_getter_bounds)
{
	if(argslen != 0)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"Arguments provided in getter");
		return;
	}
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	if (th == wrk->getSystemState()->stage->getMainWindow())
	{
		Rectangle *bounds=Class<Rectangle>::getInstanceSNoArgs(wrk);
		bounds->x = wrk->getSystemState()->getEngineData()->x;
		bounds->y = wrk->getSystemState()->getEngineData()->y;
		bounds->width = wrk->getSystemState()->getEngineData()->width;
		bounds->height = wrk->getSystemState()->getEngineData()->height;
		ret = asAtomHandler::fromObject(bounds);
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"nativeWindow.bounds getter for non-main window");
		ret = asAtomHandler::nullAtom;
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,_setter_bounds)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	_NR<Rectangle> bounds;
	ARG_CHECK(ARG_UNPACK(bounds));
	
	if (th == wrk->getSystemState()->stage->getMainWindow())
	{
		if (bounds)
		{
			if (bounds->x >= 0 
				&& bounds->y >= 0 
				&& bounds->width > 0 
				&& bounds->height > 0)
				wrk->getSystemState()->getEngineData()->setWindowPosition(bounds->x,bounds->y,bounds->width,bounds->height);
		}
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"nativeWindow.bounds setter for non-main window");
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,_getter_width)
{
	if(argslen != 0)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"Arguments provided in getter");
		return;
	}
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	if (th == wrk->getSystemState()->stage->getMainWindow())
	{
		ret = asAtomHandler::fromUInt(wrk->getSystemState()->getEngineData()->width);
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"nativeWindow.width getter for non-main window");
		ret = asAtomHandler::fromUInt(0);
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,_setter_width)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	number_t _width;
	ARG_CHECK(ARG_UNPACK(_width));
	
	if (th == wrk->getSystemState()->stage->getMainWindow())
	{
		if (_width > 0)
			wrk->getSystemState()->getEngineData()->setWindowPosition(wrk->getSystemState()->getEngineData()->x,wrk->getSystemState()->getEngineData()->y,_width,wrk->getSystemState()->getEngineData()->height);
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"nativeWindow.width setter for non-main window");
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,_getter_height)
{
	if(argslen != 0)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"Arguments provided in getter");
		return;
	}
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	if (th == wrk->getSystemState()->stage->getMainWindow())
	{
		ret = asAtomHandler::fromUInt(wrk->getSystemState()->getEngineData()->height);
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"nativeWindow.height getter for non-main window");
		ret = asAtomHandler::fromUInt(0);
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,_setter_height)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	number_t _height;
	ARG_CHECK(ARG_UNPACK(_height));
	
	if (th == wrk->getSystemState()->stage->getMainWindow())
	{
		if (_height > 0)
			wrk->getSystemState()->getEngineData()->setWindowPosition(wrk->getSystemState()->getEngineData()->x,wrk->getSystemState()->getEngineData()->y,wrk->getSystemState()->getEngineData()->width,_height);
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"nativeWindow.width setter for non-main window");
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,startMove)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	if (th != wrk->getSystemState()->stage->getMainWindow())
	{
		LOG(LOG_NOT_IMPLEMENTED,"NativeWindow.startMove for non-main window");
		ret = asAtomHandler::falseAtom;
	}
	else if (wrk->getSystemState()->getEngineData()->inFullScreenMode())
	{
		ret = asAtomHandler::falseAtom;
	}
	else if (wrk->getSystemState()->getInMouseEvent())
	{
		wrk->getSystemState()->setWindowMoveMode(true);
		ret = asAtomHandler::trueAtom;
	}
	else
	{
		LOG(LOG_NOT_IMPLEMENTED,"NativeWindow.startMove from outside MouseEvent");
		ret = asAtomHandler::falseAtom;
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,get_active)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	ret = asAtomHandler::fromBool(th->window ? (SDL_GetWindowFlags(th->window) & (SDL_WINDOW_INPUT_FOCUS|SDL_WINDOW_MOUSE_FOCUS) )!=0 : false);
}
ASFUNCTIONBODY_ATOM(NativeWindow,get_visible)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	ret = asAtomHandler::fromBool(th->window ? (SDL_GetWindowFlags(th->window) & SDL_WINDOW_HIDDEN)==0 : false);
}
ASFUNCTIONBODY_ATOM(NativeWindow,set_visible)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	bool visible;
	ARG_CHECK(ARG_UNPACK(visible));
	if (th->window)
	{
		if (visible)
			SDL_ShowWindow(th->window);
		else
			SDL_HideWindow(th->window);
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,get_alwaysInFront)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	ret = asAtomHandler::fromBool(th->window ? (SDL_GetWindowFlags(th->window) & SDL_WINDOW_ALWAYS_ON_TOP) : false);
}
ASFUNCTIONBODY_ATOM(NativeWindow,set_alwaysInFront)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	bool ontop;
	ARG_CHECK(ARG_UNPACK(ontop));
	if (th->window && (ontop != bool(SDL_GetWindowFlags(th->window) & SDL_WINDOW_ALWAYS_ON_TOP)))
	{
#if SDL_VERSION_ATLEAST(2, 0, 16)
		SDL_SetWindowAlwaysOnTop(th->window,ontop ? SDL_TRUE : SDL_FALSE);
#else
		LOG(LOG_NOT_IMPLEMENTED,"minimum SDL version for NativeWindow.alwaysInFront is 2.0.16");
#endif
	}
}
ASFUNCTIONBODY_ATOM(NativeWindow,activate)
{
	NativeWindow* th=asAtomHandler::as<NativeWindow>(obj);
	if (th->window)
	{
		SDL_RaiseWindow(th->window);
		wrk->getSystemState()->addBroadcastEvent("activate");
	}
}
