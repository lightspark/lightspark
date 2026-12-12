/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2009-2013  Alessandro Pignotti (a.pignotti@sssup.it)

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

#include "avm1filter.h"
#include "scripting/class.h"
#include "scripting/argconv.h"
#include "scripting/toplevel/Integer.h"
#include "scripting/flash/display/BitmapData.h"
#include "scripting/avm1/avm1array.h"

using namespace std;
using namespace lightspark;

AVM1BitmapFilter::AVM1BitmapFilter(ASWorker* wrk, Class_base* c, CLASS_SUBTYPE st):BitmapFilter(wrk,c,st)
{
}

void AVM1BitmapFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
}

ASFUNCTIONBODY_ATOM(AVM1BitmapFilter,_constructor)
{
	// BitmapFilter constructor doesn't throw an exception in AVM1
}

AVM1BevelFilter::AVM1BevelFilter(ASWorker* wrk, Class_base* c):BevelFilter(wrk,c)
{
}

AVM1BevelFilter::AVM1BevelFilter(ASWorker* wrk, Class_base* c, const BEVELFILTER& filter):BevelFilter(wrk,c,filter)
{
}

void AVM1BevelFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_getter_angle),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_setter_angle),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_getter_blurX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_setter_blurX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_getter_blurY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_setter_blurY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_getter_distance),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_setter_distance),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("highlightAlpha","",c->getSystemState()->getBuiltinFunction(_getter_highlightAlpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("highlightAlpha","",c->getSystemState()->getBuiltinFunction(_setter_highlightAlpha),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("highlightColor","",c->getSystemState()->getBuiltinFunction(_getter_highlightColor),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("highlightColor","",c->getSystemState()->getBuiltinFunction(_setter_highlightColor),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_getter_knockout),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_setter_knockout),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_getter_quality),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_setter_quality),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("shadowAlpha","",c->getSystemState()->getBuiltinFunction(_getter_shadowAlpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("shadowAlpha","",c->getSystemState()->getBuiltinFunction(_setter_shadowAlpha),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("shadowColor","",c->getSystemState()->getBuiltinFunction(_getter_shadowColor),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("shadowColor","",c->getSystemState()->getBuiltinFunction(_setter_shadowColor),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_getter_strength),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_setter_strength),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("type","",c->getSystemState()->getBuiltinFunction(_getter_type),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("type","",c->getSystemState()->getBuiltinFunction(_setter_type),SETTER_METHOD,false,false);
}

AVM1BlurFilter::AVM1BlurFilter(ASWorker* wrk, Class_base* c):BlurFilter(wrk,c)
{
}

AVM1BlurFilter::AVM1BlurFilter(ASWorker* wrk, Class_base* c, const BLURFILTER& filter):BlurFilter(wrk,c,filter)
{
}

void AVM1BlurFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_getter_blurX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_setter_blurX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_getter_blurY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_setter_blurY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_getter_quality),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_setter_quality),SETTER_METHOD,false,false);
}


AVM1ColorMatrixFilter::AVM1ColorMatrixFilter(ASWorker* wrk, Class_base* c):ColorMatrixFilter(wrk,c)
{
}
AVM1ColorMatrixFilter::AVM1ColorMatrixFilter(ASWorker* wrk, Class_base* c, const COLORMATRIXFILTER& filter):
	ColorMatrixFilter(wrk,c,filter)
{
}
void AVM1ColorMatrixFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrix","",c->getSystemState()->getBuiltinFunction(_getter_matrix),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrix","",c->getSystemState()->getBuiltinFunction(setMatrix),SETTER_METHOD,false,false);
}
ASFUNCTIONBODY_ATOM(AVM1ColorMatrixFilter,_constructor)
{
	if (argslen == 0 || !asAtomHandler::is<AVM1Array>(args[0]))
	{
		// avoid exception on unusable argument
		AVM1Array* ar = Class<AVM1Array>::getInstanceSNoArgs(wrk);
		// fill with identity matrix
		for (uint32_t i = 0; i < 20; i++)
		{
			asAtom a = asAtomHandler::fromInt(i%6 == 0 ? 1 : 0);
			ar->push(a);
		}
		asAtom newarg = asAtomHandler::fromObject(ar);
		ColorMatrixFilter::_constructor(ret,wrk,obj,&newarg,1);
		ar->decRef();
	}
	else
		ColorMatrixFilter::_constructor(ret,wrk,obj,args,argslen);
}
ASFUNCTIONBODY_ATOM(AVM1ColorMatrixFilter,setMatrix)
{
	AVM1ColorMatrixFilter* th = asAtomHandler::as<AVM1ColorMatrixFilter>(obj);
	if (argslen)
	{
		if (asAtomHandler::is<AVM1Array>(args[0]))
		{
			ASATOM_INCREF(args[0]);
			th->matrix = _MR(asAtomHandler::as<AVM1Array>(args[0]));
		}
		else
			th->matrix.reset();
	}
}

AVM1ConvolutionFilter::AVM1ConvolutionFilter(ASWorker* wrk, Class_base* c):ConvolutionFilter(wrk,c)
{
}

AVM1ConvolutionFilter::AVM1ConvolutionFilter(ASWorker* wrk, Class_base* c, const CONVOLUTIONFILTER& filter):ConvolutionFilter(wrk,c,filter)
{
}

void AVM1ConvolutionFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrix","",c->getSystemState()->getBuiltinFunction(_getter_matrix),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrix","",c->getSystemState()->getBuiltinFunction(setMatrix),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_getter_alpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_setter_alpha),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("bias","",c->getSystemState()->getBuiltinFunction(_getter_bias),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("bias","",c->getSystemState()->getBuiltinFunction(_setter_bias),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("clamp","",c->getSystemState()->getBuiltinFunction(_getter_clamp),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("clamp","",c->getSystemState()->getBuiltinFunction(_setter_clamp),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_getter_color),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_setter_color),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("divisor","",c->getSystemState()->getBuiltinFunction(_getter_divisor),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("divisor","",c->getSystemState()->getBuiltinFunction(_setter_divisor),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrixX","",c->getSystemState()->getBuiltinFunction(_getter_matrixX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrixX","",c->getSystemState()->getBuiltinFunction(_setter_matrixX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrixY","",c->getSystemState()->getBuiltinFunction(_getter_matrixY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("matrixY","",c->getSystemState()->getBuiltinFunction(_setter_matrixY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("preserveAlpha","",c->getSystemState()->getBuiltinFunction(_getter_preserveAlpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("preserveAlpha","",c->getSystemState()->getBuiltinFunction(_setter_preserveAlpha),SETTER_METHOD,false,false);
}
ASFUNCTIONBODY_ATOM(AVM1ConvolutionFilter,setMatrix)
{
	AVM1ConvolutionFilter* th = asAtomHandler::as<AVM1ConvolutionFilter>(obj);
	if (argslen)
	{
		if (asAtomHandler::is<AVM1Array>(args[0]))
		{
			ASATOM_INCREF(args[0]);
			th->matrix = _MR(asAtomHandler::as<AVM1Array>(args[0]));
		}
		else
			th->matrix.reset();
	}
}

AVM1DisplacementMapFilter::AVM1DisplacementMapFilter(ASWorker* wrk, Class_base* c):DisplacementMapFilter(wrk,c)
{
}
void AVM1DisplacementMapFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_getter_alpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_setter_alpha),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_getter_color),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_setter_color),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("componentX","",c->getSystemState()->getBuiltinFunction(_getter_componentX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("componentX","",c->getSystemState()->getBuiltinFunction(_setter_componentX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("componentY","",c->getSystemState()->getBuiltinFunction(_getter_componentY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("componentY","",c->getSystemState()->getBuiltinFunction(_setter_componentY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("mapBitmap","",c->getSystemState()->getBuiltinFunction(_getter_mapBitmap),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("mapBitmap","",c->getSystemState()->getBuiltinFunction(_setter_mapBitmap),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("mapPoint","",c->getSystemState()->getBuiltinFunction(_getter_mapPoint),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("mapPoint","",c->getSystemState()->getBuiltinFunction(_setter_mapPoint),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("mode","",c->getSystemState()->getBuiltinFunction(_getter_mode),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("mode","",c->getSystemState()->getBuiltinFunction(_setter_mode),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("scaleX","",c->getSystemState()->getBuiltinFunction(_getter_scaleX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("scaleX","",c->getSystemState()->getBuiltinFunction(_setter_scaleX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("scaleY","",c->getSystemState()->getBuiltinFunction(_getter_scaleY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("scaleY","",c->getSystemState()->getBuiltinFunction(_setter_scaleY),SETTER_METHOD,false,false);
}

AVM1DropShadowFilter::AVM1DropShadowFilter(ASWorker* wrk, Class_base* c):DropShadowFilter(wrk,c)
{
}

AVM1DropShadowFilter::AVM1DropShadowFilter(ASWorker* wrk, Class_base* c, const DROPSHADOWFILTER& filter):DropShadowFilter(wrk,c,filter)
{
}
void AVM1DropShadowFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_getter_alpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_setter_alpha),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_getter_angle),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_setter_angle),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_getter_blurX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_setter_blurX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_getter_blurY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_setter_blurY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_getter_color),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_setter_color),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_getter_distance),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_setter_distance),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("hideObject","",c->getSystemState()->getBuiltinFunction(_getter_hideObject),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("hideObject","",c->getSystemState()->getBuiltinFunction(_setter_hideObject),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("inner","",c->getSystemState()->getBuiltinFunction(_getter_inner),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("inner","",c->getSystemState()->getBuiltinFunction(_setter_inner),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_getter_knockout),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_setter_knockout),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_getter_quality),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_setter_quality),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_getter_strength),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_setter_strength),SETTER_METHOD,false,false);
}

AVM1GlowFilter::AVM1GlowFilter(ASWorker* wrk, Class_base* c):GlowFilter(wrk,c)
{
}

AVM1GlowFilter::AVM1GlowFilter(ASWorker* wrk, Class_base* c, const GLOWFILTER& filter):GlowFilter(wrk,c,filter)
{
}

void AVM1GlowFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_getter_alpha),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alpha","",c->getSystemState()->getBuiltinFunction(_setter_alpha),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_getter_blurX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_setter_blurX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_getter_blurY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_setter_blurY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_getter_color),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("color","",c->getSystemState()->getBuiltinFunction(_setter_color),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("inner","",c->getSystemState()->getBuiltinFunction(_getter_inner),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("inner","",c->getSystemState()->getBuiltinFunction(_setter_inner),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_getter_knockout),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_setter_knockout),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_getter_quality),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_setter_quality),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_getter_strength),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_setter_strength),SETTER_METHOD,false,false);
}

AVM1GradientGlowFilter::AVM1GradientGlowFilter(ASWorker* wrk, Class_base* c):GradientGlowFilter(wrk,c)
{
}

AVM1GradientGlowFilter::AVM1GradientGlowFilter(ASWorker* wrk, Class_base* c, const GRADIENTGLOWFILTER& filter):GradientGlowFilter(wrk,c,filter)
{
}

void AVM1GradientGlowFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_getter_angle),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_setter_angle),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_getter_distance),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_setter_distance),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("colors","",c->getSystemState()->getBuiltinFunction(_getter_colors),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("colors","",c->getSystemState()->getBuiltinFunction(_setter_colors),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alphas","",c->getSystemState()->getBuiltinFunction(_getter_alphas),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alphas","",c->getSystemState()->getBuiltinFunction(_setter_alphas),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("ratios","",c->getSystemState()->getBuiltinFunction(_getter_ratios),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("ratios","",c->getSystemState()->getBuiltinFunction(_setter_ratios),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_getter_blurX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_setter_blurX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_getter_blurY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_setter_blurY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_getter_strength),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_setter_strength),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_getter_quality),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_setter_quality),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("type","",c->getSystemState()->getBuiltinFunction(_getter_type),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("type","",c->getSystemState()->getBuiltinFunction(_setter_type),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_getter_knockout),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_setter_knockout),SETTER_METHOD,false,false);
}

AVM1GradientBevelFilter::AVM1GradientBevelFilter(ASWorker* wrk, Class_base* c):GradientBevelFilter(wrk,c)
{
}

AVM1GradientBevelFilter::AVM1GradientBevelFilter(ASWorker* wrk, Class_base* c, const GRADIENTBEVELFILTER& filter):GradientBevelFilter(wrk,c,filter)
{
}

void AVM1GradientBevelFilter::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_DYNAMIC_NOT_FINAL);
	c->prototype->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(clone),NORMAL_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alphas","",c->getSystemState()->getBuiltinFunction(_getter_alphas),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("alphas","",c->getSystemState()->getBuiltinFunction(_setter_alphas),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_getter_angle),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("angle","",c->getSystemState()->getBuiltinFunction(_setter_angle),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_getter_blurX),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurX","",c->getSystemState()->getBuiltinFunction(_setter_blurX),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_getter_blurY),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("blurY","",c->getSystemState()->getBuiltinFunction(_setter_blurY),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("colors","",c->getSystemState()->getBuiltinFunction(_getter_colors),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("colors","",c->getSystemState()->getBuiltinFunction(_setter_colors),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_getter_distance),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("distance","",c->getSystemState()->getBuiltinFunction(_setter_distance),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_getter_knockout),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("knockout","",c->getSystemState()->getBuiltinFunction(_setter_knockout),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_getter_quality),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("quality","",c->getSystemState()->getBuiltinFunction(_setter_quality),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("ratios","",c->getSystemState()->getBuiltinFunction(_getter_ratios),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("ratios","",c->getSystemState()->getBuiltinFunction(_setter_ratios),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_getter_strength),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("strength","",c->getSystemState()->getBuiltinFunction(_setter_strength),SETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("type","",c->getSystemState()->getBuiltinFunction(_getter_type),GETTER_METHOD,false,false);
	c->prototype->setDeclaredMethodByQName("type","",c->getSystemState()->getBuiltinFunction(_setter_type),SETTER_METHOD,false,false);
}
