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

#include "scripting/flash/events/NativeWindowDisplayStateEvent.h"
#include "scripting/argconv.h"

using namespace std;
using namespace lightspark;

Event* NativeWindowDisplayStateEvent::cloneImpl() const
{
	NativeWindowDisplayStateEvent *clone = Class<NativeWindowDisplayStateEvent>::getInstanceS(getInstanceWorker());
	clone->beforeDisplayState = beforeDisplayState;
	clone->afterDisplayState = afterDisplayState;
	// Event
	clone->type = type;
	clone->bubbles = bubbles;
	clone->cancelable = cancelable;
	return clone;
}

NativeWindowDisplayStateEvent::NativeWindowDisplayStateEvent(ASWorker* wrk, Class_base* c, const tiny_string& _type):Event(wrk,c, _type)
{
	subtype=SUBTYPE_NATIVEWINDOWDISPLAYSTATEEVENT;
}

void NativeWindowDisplayStateEvent::sinit(Class_base* c)
{
	CLASS_SETUP(c, Event, _constructor, CLASS_SEALED);
	c->setVariableAtomByQName("DISPLAY_STATE_CHANGE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"displayStateChange"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("DISPLAY_STATE_CHANGING",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"displayStateChanging"),CONSTANT_TRAIT);
	c->setDeclaredMethodByQName("toString","",c->getSystemState()->getBuiltinFunction(_toString,0,Class<ASString>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	REGISTER_GETTER_RESULTTYPE(c, afterDisplayState, ASString);
	REGISTER_GETTER_RESULTTYPE(c, beforeDisplayState, ASString);
}

ASFUNCTIONBODY_GETTER(NativeWindowDisplayStateEvent, afterDisplayState)
ASFUNCTIONBODY_GETTER(NativeWindowDisplayStateEvent, beforeDisplayState)

ASFUNCTIONBODY_ATOM(NativeWindowDisplayStateEvent,_toString)
{
	NativeWindowDisplayStateEvent* th=asAtomHandler::as<NativeWindowDisplayStateEvent>(obj);
	tiny_string res = "[NativeWindowDisplayStateEvent type=\"";
	res += th->type;
	res += "\" bubbles=";
	res += th->bubbles ? "true" : "false";
	res += " cancelable=";
	res += th->cancelable ? "true" : "false";
	res += " eventPhase=";
	res += Number::toString(th->eventPhase);
	res += " beforeDisplayState=\"";
	res += th->beforeDisplayState;
	res += "\"";
	res += " afterDisplayState=\"";
	res += th->afterDisplayState;
	res += "\"";
	res += "]";
	ret = asAtomHandler::fromString(wrk->getSystemState(),res);
}
