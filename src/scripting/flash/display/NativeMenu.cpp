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

#include "scripting/flash/display/NativeMenu.h"
#include "scripting/toplevel/Array.h"
#include "scripting/class.h"
#include "scripting/argconv.h"
using namespace lightspark;

NativeMenu::NativeMenu(ASWorker* wrk, Class_base* c)
	:EventDispatcher(wrk,c)
{
	subtype=SUBTYPE_NATIVEMENU;
	items=asAtomHandler::fromObject(Class<Array>::getInstanceSNoArgs(wrk));
}

void NativeMenu::sinit(Class_base* c)
{
	CLASS_SETUP(c, EventDispatcher, _constructor, CLASS_SEALED);
	c->setDeclaredMethodByQName("addItem","",c->getSystemState()->getBuiltinFunction(addItem,1),NORMAL_METHOD,true);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,items,Array);
}

ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(NativeMenu,items,asAtomHandler::fromType(T_ARRAY))

ASFUNCTIONBODY_ATOM(NativeMenu,_constructor)
{
	LOG(LOG_NOT_IMPLEMENTED,"NativeMenu is a stub");
	EventDispatcher::_constructor(ret,wrk,obj,nullptr,0);
}
ASFUNCTIONBODY_ATOM(NativeMenu,addItem)
{
	NativeMenu* th=asAtomHandler::as<NativeMenu>(obj);
	asAtom item = asAtomHandler::invalidAtom;
	ARG_CHECK(ARG_UNPACK(item));
	if (!asAtomHandler::is<NativeMenuItem>(item))
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"item");
		return;
	}
	ASObject* ar = asAtomHandler::getObject(th->items);
	if (ar->is<Array>())
	{
		ASATOM_INCREF(item);
		ar->as<Array>()->push(item);
	}
}

void NativeMenu::finalize()
{
	ASATOM_REMOVESTOREDMEMBER(items);
	items = asAtomHandler::invalidAtom;
	EventDispatcher::finalize();
}

bool NativeMenu::destruct()
{
	ASATOM_REMOVESTOREDMEMBER(items);
	items=asAtomHandler::fromObject(Class<Array>::getInstanceSNoArgs(getInstanceWorker()));
	return EventDispatcher::destruct();
}

void NativeMenu::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	EventDispatcher::prepareShutdown();
	ASATOM_PREPARESHUTDOWN(items);
}

bool NativeMenu::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = EventDispatcher::countCylicMemberReferences(gcstate);
	ASObject* o = asAtomHandler::getObject(items);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}
