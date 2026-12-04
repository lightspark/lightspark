/**************************************************************************
    Lightspark, a free flash player implementation

	Copyright (C) 2009-2013  Alessandro Pignotti (a.pignotti@sssup.it)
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

#ifndef SCRIPTING_FLASH_EVENTS_NETSTATUSEVENT_H
#define SCRIPTING_FLASH_EVENTS_NETSTATUSEVENT_H 1

#include "scripting/flash/events/flashevents.h"

namespace lightspark
{

class NetStatusEvent: public Event
{
private:
	Event* cloneImpl() const override ;
public:
	NetStatusEvent(ASWorker* wrk,Class_base* cb, const tiny_string& l="", const tiny_string& c="", const tiny_string& description="", const tiny_string& details="");
	static void sinit(Class_base*);
	ASFUNCTION_ATOM(_constructor);
	ASFUNCTION_ATOM(_toString);
	tiny_string statuscode;
};

}
#endif /* SCRIPTING_FLASH_EVENTS_NETSTATUSEVENT_H */
