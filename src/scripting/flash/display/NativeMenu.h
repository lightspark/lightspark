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

#ifndef SCRIPTING_FLASH_DISPLAY_NATIVEMENU_H
#define SCRIPTING_FLASH_DISPLAY_NATIVEMENU_H

#include "asobject.h"
#include "scripting/flash/events/flashevents.h"

namespace lightspark
{

class NativeMenu: public EventDispatcher
{
public:
	NativeMenu(ASWorker* wrk,Class_base* c);
	static void sinit(Class_base* c);
	void finalize() override;
	bool destruct() override;
	void prepareShutdown() override;
	bool countCylicMemberReferences(garbagecollectorstate& gcstate) override;
	ASFUNCTION_ATOM(_constructor);
	ASFUNCTION_ATOM(addItem);
	ASPROPERTY_GETTER_SETTER_ATOM(items);
};

}
#endif // SCRIPTING_FLASH_DISPLAY_NATIVEMENU_H
