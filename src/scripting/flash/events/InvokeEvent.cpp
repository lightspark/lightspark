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

#include "scripting/flash/events/InvokeEvent.h"
#include "scripting/argconv.h"
#include "scripting/flash/filesystem/flashfilesystem.h"
#include "scripting/toplevel/Array.h"

using namespace std;
using namespace lightspark;

Event* InvokeEvent::cloneImpl() const
{
	InvokeEvent *clone = Class<InvokeEvent>::getInstanceS(getInstanceWorker());
	ASATOM_ADDSTOREDMEMBER(arguments);
	clone->arguments.uintval = arguments.uintval;
	ASATOM_ADDSTOREDMEMBER(currentDirectory);
	clone->currentDirectory.uintval = currentDirectory.uintval;
	clone->reason = reason;
	// Event
	clone->type = type;
	clone->bubbles = bubbles;
	clone->cancelable = cancelable;
	return clone;
}

InvokeEvent::InvokeEvent(ASWorker* wrk, Class_base* c, ASFile* _dir, Array* _args, tiny_string _reason)
	:Event(wrk,c, "invoke")
	,currentDirectory(_dir==nullptr? asAtomHandler::nullAtom : asAtomHandler::fromObject(_dir))
	,arguments(_args==nullptr? asAtomHandler::fromObject(Class<Array>::getInstanceSNoArgs(wrk)) : asAtomHandler::fromObject(_args))
	,reason(_reason)
{
	subtype=SUBTYPE_INVOKEEVENT;
	if (_dir)
		_dir->addStoredMember();
	if (_args)
		_args->addStoredMember();
}

void InvokeEvent::sinit(Class_base* c)
{
	CLASS_SETUP(c, Event, _constructor, CLASS_SEALED);
	c->setVariableAtomByQName("INVOKE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"invoke"),CONSTANT_TRAIT);
	REGISTER_GETTER_RESULTTYPE(c, arguments, Array);
	REGISTER_GETTER_RESULTTYPE(c, currentDirectory, ASFile);
	REGISTER_GETTER_RESULTTYPE(c, reason, ASString);
}

ASFUNCTIONBODY_ATOM(InvokeEvent,_constructor)
{
	InvokeEvent* th = asAtomHandler::as<InvokeEvent>(obj);
	uint32_t baseClassArgs=imin(argslen,3);
	Event::_constructor(ret,wrk,obj,args,baseClassArgs);
	th->currentDirectory = asAtomHandler::invalidAtom;
	th->arguments = asAtomHandler::invalidAtom;
	ARG_CHECK(ARG_UNPACK(th->currentDirectory,asAtomHandler::nullAtom)(th->arguments,asAtomHandler::nullAtom)(th->reason,""));
	if (!asAtomHandler::isNull(th->currentDirectory)
		&& !asAtomHandler::is<ASFile>(th->currentDirectory))
	{
		createError<ArgumentError>(wrk,kCheckTypeFailedError,
								   asAtomHandler::toObject(th->currentDirectory,wrk)->getClassName(),
								   "?"); // TODO
		return;
	}
	if (!asAtomHandler::isNull(th->arguments)
		&& !asAtomHandler::is<Array>(th->arguments))
	{
		createError<ArgumentError>(wrk,kCheckTypeFailedError,
								   asAtomHandler::toObject(th->arguments,wrk)->getClassName(),
								   "?"); // TODO
		return;
	}
	ASATOM_ADDSTOREDMEMBER(th->currentDirectory);
	ASATOM_ADDSTOREDMEMBER(th->arguments);
}

ASFUNCTIONBODY_GETTER(InvokeEvent, arguments)
ASFUNCTIONBODY_GETTER(InvokeEvent, currentDirectory)
ASFUNCTIONBODY_GETTER(InvokeEvent, reason)

