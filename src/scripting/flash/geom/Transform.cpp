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

#include "backends/graphics.h"
#include "scripting/abc.h"
#include "scripting/flash/geom/flashgeom.h"
#include "scripting/flash/geom/Transform.h"
#include "scripting/flash/geom/Matrix3D.h"
#include "scripting/flash/geom/Point.h"
#include "scripting/flash/geom/Rectangle.h"
#include "scripting/argconv.h"
#include "scripting/toplevel/Number.h"
#include "scripting/toplevel/UInteger.h"
#include "scripting/toplevel/Vector.h"
#include "scripting/flash/display/BitmapContainer.h"
#include "scripting/flash/display/Stage.h"
#include "scripting/avm1/avm1colortransform.h"

using namespace lightspark;
using namespace std;

Transform::Transform(ASWorker* wrk, Class_base* c):ASObject(wrk,c),owner(nullptr),perspectiveProjection(Class<PerspectiveProjection>::getInstanceSNoArgs(wrk))
{
	subtype=SUBTYPE_TRANSFORM;
}
Transform::Transform(ASWorker* wrk,Class_base* c, DisplayObject* o):ASObject(wrk,c),owner(o),perspectiveProjection(Class<PerspectiveProjection>::getInstanceSNoArgs(wrk))
{
	subtype=SUBTYPE_TRANSFORM;
}

bool Transform::destruct()
{
	owner=nullptr;
	perspectiveProjection.reset();
	matrix3D.reset();
	return destructIntern();
}

void Transform::finalize()
{
	owner=nullptr;
	perspectiveProjection.reset();
	matrix3D.reset();
}

void Transform::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	ASObject::prepareShutdown();
	if (owner)
		owner->prepareShutdown();
	if (perspectiveProjection)
		perspectiveProjection->prepareShutdown();
	if (matrix3D)
		matrix3D->prepareShutdown();
}

bool Transform::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = ASObject::countCylicMemberReferences(gcstate);
	if (perspectiveProjection)
		ret = perspectiveProjection->countAllCylicMemberReferences(gcstate) || ret;
	if (matrix3D)
		ret = matrix3D->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}

void Transform::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_SEALED);
	c->isReusable = true;
	c->setDeclaredMethodByQName("colorTransform","",c->getSystemState()->getBuiltinFunction(_getColorTransform,0,Class<ColorTransform>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("colorTransform","",c->getSystemState()->getBuiltinFunction(_setColorTransform),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("matrix","",c->getSystemState()->getBuiltinFunction(_setMatrix),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("matrix","",c->getSystemState()->getBuiltinFunction(_getMatrix,0,Class<Matrix>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("concatenatedMatrix","",c->getSystemState()->getBuiltinFunction(_getConcatenatedMatrix,0,Class<Matrix>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("pixelBounds","",c->getSystemState()->getBuiltinFunction(_getPixelBounds,0,Class<Rectangle>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("getRelativeMatrix3D","",c->getSystemState()->getBuiltinFunction(getRelativeMatrix3D,1,Class<Matrix3D>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("concatenatedColorTransform","",c->getSystemState()->getBuiltinFunction(_getConcatenatedColorTransform,0,Class<ColorTransform>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);

	REGISTER_GETTER_SETTER_RESULTTYPE(c, perspectiveProjection, PerspectiveProjection);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, matrix3D, Matrix3D);
}
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(Transform, perspectiveProjection)
ASFUNCTIONBODY_GETTER_SETTER_CB(Transform, matrix3D,onSetMatrix3D)

ASFUNCTIONBODY_ATOM(Transform,_constructor)
{
	// not mentioned in specs but Adobe seems to allow a constructor that accepts a DisplayObject as parameter
	Transform* th=asAtomHandler::as<Transform>(obj);
	asAtom owner = asAtomHandler::invalidAtom;
	ARG_CHECK(ARG_UNPACK(owner));
	if (!asAtomHandler::is<DisplayObject>(owner))
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError, "0");
		return;
	}
	th->owner = asAtomHandler::as<DisplayObject>(owner);
	th->owner->addOwnedObject(th);
}

void Transform::onSetMatrix3D(_NR<Matrix3D> oldValue)
{
	owner->setMatrix3D(this->matrix3D);
}

ASFUNCTIONBODY_ATOM(Transform,_getMatrix)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	assert_and_throw(argslen==0);
	if (th->owner->hasMatrix3D)
	{
		asAtomHandler::setNull(ret);
		return;
	}
	const MATRIX& res=th->owner->getMatrix();
	ret = asAtomHandler::fromObject(Class<Matrix>::getInstanceS(wrk,res));
}

ASFUNCTIONBODY_ATOM(Transform,_setMatrix)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	asAtom m = asAtomHandler::invalidAtom;
	ARG_CHECK(ARG_UNPACK(m));
	if (asAtomHandler::isNull(m))
		return;
	if (asAtomHandler::is<Matrix>(m))
	{
		MATRIX m2 = asAtomHandler::as<Matrix>(m)->getMATRIX();
		th->owner->setMatrix(m2);
	}
	else
	{
		createError<ArgumentError>(wrk,kCheckTypeFailedError,
								   asAtomHandler::getClass(m,wrk->getSystemState())->getQualifiedClassName(),
								   Class<Matrix>::getClass(wrk->getSystemState())->getQualifiedClassName());
	}
}

ASFUNCTIONBODY_ATOM(Transform,_getColorTransform)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	ColorTransform* ct =  Class<ColorTransform>::getInstanceS(wrk,th->owner->colorTransform);

	ret = asAtomHandler::fromObject(ct);
}

ASFUNCTIONBODY_ATOM(Transform,_setColorTransform)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	_NR<ColorTransform> ct;
	ARG_CHECK(ARG_UNPACK(ct));
	if (ct.isNull())
	{
		createError<TypeError>(wrk,kNullPointerError, "colorTransform");
		return;
	}
	if (!th->owner)
	{
		LOG(LOG_ERROR,"***setcolortransform no owner:"<<th->toDebugString());
		wrk->dumpStacktrace();
		int x=0;
	}

	th->owner->colorTransform = *ct.getPtr();
	th->owner->hasChanged=true;
	if (th->owner->isOnStage())
		th->owner->requestInvalidation(wrk->getSystemState());
	else
		th->owner->requestInvalidationFilterParent();
}

ASFUNCTIONBODY_ATOM(Transform,_getConcatenatedMatrix)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	ret = asAtomHandler::fromObject(Class<Matrix>::getInstanceS(wrk,th->getConcatenatedMatrix()));
}

MATRIX Transform::getConcatenatedMatrix()
{
	MATRIX m = owner->getConcatenatedMatrix(true,false);
	if (!owner->isOnStage() || owner->is<Stage>())
	{
		// for some strange reason the stage quality seems to affect the concatenated matrix if we are not on stage
		// see https://stackoverflow.com/questions/72766754/flash-stage-quality-affects-displayobject-transform-concatenatedmatrix-scali
		MATRIX sm;
		tiny_string s= getSystemState()->stage->quality;
		if (s == "low")
			sm.scale(20.0,20.0);
		else if (s == "medium")
			sm.scale(10.0,10.0);
		else if (s == "best" || s=="high")
			sm.scale(5.0,5.0);
		else if (s == "8x8" || s=="8x8linear")
			sm.scale(2.5,2.5);
		else if (s == "16x16" || s=="16x16linear")
			sm.scale(1.25,1.25);
		m = m.multiplyMatrix(sm);
	}
	return m;
}
ASFUNCTIONBODY_ATOM(Transform,_getPixelBounds)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	assert_and_throw(argslen==0);
	Rectangle* rc = Class<Rectangle>::getInstanceSNoArgs(wrk);
	number_t xmin,ymin,xmax,ymax;
	MATRIX m = th->getConcatenatedMatrix();
	if (th->owner->getBounds(xmin,xmax,ymin,ymax,m))
	{
		rc->x = xmin/TWIPS_FACTOR;
		rc->y = ymin/TWIPS_FACTOR;
		rc->width=xmax/TWIPS_FACTOR-xmin/TWIPS_FACTOR;
		rc->height=ymax/TWIPS_FACTOR-ymin/TWIPS_FACTOR;
	}
	ret = asAtomHandler::fromObject(rc);
}
ASFUNCTIONBODY_ATOM(Transform,getRelativeMatrix3D)
{
	//Transform* th=asAtomHandler::as<Transform>(obj);
	LOG(LOG_NOT_IMPLEMENTED,"Transform.getRelativeMatrix3D");
	ret = asAtomHandler::nullAtom;
}

ASFUNCTIONBODY_ATOM(Transform,_getConcatenatedColorTransform)
{
	Transform* th=asAtomHandler::as<Transform>(obj);
	ColorTransformBase ct = th->owner->colorTransform;
	DisplayObject* p = th->owner->getParent();
	while (p)
	{
		ct = p->colorTransform.multiplyTransform(ct);
		p = p->getParent();
	}
	ColorTransform* colortransform = Class<ColorTransform>::getInstanceS(wrk,ct);
	ret = asAtomHandler::fromObject(colortransform);
}
