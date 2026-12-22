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

#include "Screen.h"
#include "scripting/class.h"
#include "scripting/argconv.h"
#include "scripting/flash/geom/Rectangle.h"

using namespace lightspark;

Screen::Screen(ASWorker* wrk, Class_base* c)
	:EventDispatcher(wrk,c)
	,screenIndex(0)
{
	subtype = SUBTYPE_SCREEN;
}

void Screen::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, EventDispatcher, CLASS_SEALED | CLASS_FINAL);
	REGISTER_GETTER_STATIC_RESULTTYPE(c,mainScreen,Screen);
	REGISTER_GETTER_RESULTTYPE(c,bounds,Rectangle);
	REGISTER_GETTER_RESULTTYPE(c,visibleBounds,Rectangle);
}
ASFUNCTIONBODY_GETTER_STATIC(Screen,mainScreen)

ASFUNCTIONBODY_ATOM(Screen,_getter_bounds)
{
	if(argslen != 0)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"Arguments provided in getter");
		return;
	}
	Screen* th=asAtomHandler::as<Screen>(obj);
	SDL_Rect screensize;
	SDL_GetDisplayBounds(th->screenIndex,&screensize);
	Rectangle *bounds=Class<Rectangle>::getInstanceSNoArgs(wrk);
	bounds->x = screensize.x;
	bounds->y = screensize.y;
	bounds->width = screensize.w;
	bounds->height = screensize.h;
	ret = asAtomHandler::fromObject(bounds);
}
ASFUNCTIONBODY_ATOM(Screen,_getter_visibleBounds)
{
	if(argslen != 0)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"Arguments provided in getter");
		return;
	}
	Screen* th=asAtomHandler::as<Screen>(obj);
	SDL_Rect useablescreensize;
	SDL_GetDisplayUsableBounds(th->screenIndex,&useablescreensize);
	Rectangle *bounds=Class<Rectangle>::getInstanceSNoArgs(wrk);
	bounds->x = useablescreensize.x;
	bounds->y = useablescreensize.y;
	bounds->width = useablescreensize.w;
	bounds->height = useablescreensize.h;
	ret = asAtomHandler::fromObject(bounds);
}
