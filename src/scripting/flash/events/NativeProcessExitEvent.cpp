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

#include "scripting/flash/events/NativeProcessExitEvent.h"
#include "scripting/argconv.h"

using namespace std;
using namespace lightspark;

Event* NativeProcessExitEvent::cloneImpl() const
{
	NativeProcessExitEvent *clone = Class<NativeProcessExitEvent>::getInstanceS(getInstanceWorker());
	clone->exitCode = exitCode;
	// Event
	clone->type = type;
	clone->bubbles = bubbles;
	clone->cancelable = cancelable;
	return clone;
}

NativeProcessExitEvent::NativeProcessExitEvent(ASWorker* wrk, Class_base* c)
	:Event(wrk,c, "exit")
	,exitCode(0)
{
	subtype=SUBTYPE_NATIVEPROCESSEXITEVENT;
}

void NativeProcessExitEvent::sinit(Class_base* c)
{
	CLASS_SETUP(c, Event, _constructor, CLASS_SEALED);
	c->setVariableAtomByQName("EXIT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"exit"),CONSTANT_TRAIT);
	c->setDeclaredMethodByQName("toString","",c->getSystemState()->getBuiltinFunction(_toString,0,Class<ASString>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	REGISTER_GETTER_RESULTTYPE(c, exitCode, Number);
}

ASFUNCTIONBODY_GETTER(NativeProcessExitEvent, exitCode)

ASFUNCTIONBODY_ATOM(NativeProcessExitEvent,_toString)
{
	NativeProcessExitEvent* th=asAtomHandler::as<NativeProcessExitEvent>(obj);
	tiny_string res = "[NativeProcessExitEvent type=\"";
	res += th->type;
	res += "\" bubbles=";
	res += th->bubbles ? "true" : "false";
	res += " cancelable=";
	res += th->cancelable ? "true" : "false";
	res += " eventPhase=";
	res += Number::toString(th->eventPhase);
	res += " exitCode=";
	res += Number::toString(th->exitCode);
	res += "]";
	ret = asAtomHandler::fromString(wrk->getSystemState(),res);
}
