/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2011-2013  Alessandro Pignotti (a.pignotti@sssup.it)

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

#ifndef SCRIPTING_AVM1_AVM1FILTER_H
#define SCRIPTING_AVM1_AVM1FILTER_H


#include "scripting/flash/filters/flashfilters.h"
#include "scripting/flash/filters/BevelFilter.h"
#include "scripting/flash/filters/BlurFilter.h"
#include "scripting/flash/filters/ColorMatrixFilter.h"
#include "scripting/flash/filters/ConvolutionFilter.h"
#include "scripting/flash/filters/DropShadowFilter.h"
#include "scripting/flash/filters/DisplacementMapFilter.h"
#include "scripting/flash/filters/GlowFilter.h"
#include "scripting/flash/filters/GradientBevelFilter.h"
#include "scripting/flash/filters/GradientGlowFilter.h"


namespace lightspark
{

class AVM1BitmapFilter: public BitmapFilter
{
public:
	AVM1BitmapFilter(ASWorker* wrk,Class_base* c, CLASS_SUBTYPE st=SUBTYPE_BITMAPFILTER);
	static void sinit(Class_base* c);
	ASFUNCTION_ATOM(_constructor);
};

class AVM1BevelFilter: public BevelFilter
{
public:
	AVM1BevelFilter(ASWorker* wrk,Class_base* c);
	AVM1BevelFilter(ASWorker* wrk,Class_base* c,const BEVELFILTER& filter);
	static void sinit(Class_base* c);
};

class AVM1BlurFilter: public BlurFilter
{
public:
	AVM1BlurFilter(ASWorker* wrk,Class_base* c);
	AVM1BlurFilter(ASWorker* wrk,Class_base* c,const BLURFILTER& filter);
	static void sinit(Class_base* c);
};

class AVM1ColorMatrixFilter: public ColorMatrixFilter
{
public:
	AVM1ColorMatrixFilter(ASWorker* wrk,Class_base* c);
	AVM1ColorMatrixFilter(ASWorker* wrk,Class_base* c,const COLORMATRIXFILTER& filter);
	static void sinit(Class_base* c);
	ASFUNCTION_ATOM(_constructor);
	ASFUNCTION_ATOM(setMatrix);
};

class AVM1ConvolutionFilter: public ConvolutionFilter
{
public:
	AVM1ConvolutionFilter(ASWorker* wrk,Class_base* c);
	AVM1ConvolutionFilter(ASWorker* wrk,Class_base* c,const CONVOLUTIONFILTER& filter);
	static void sinit(Class_base* c);
	ASFUNCTION_ATOM(setMatrix);
};

class AVM1DisplacementMapFilter: public DisplacementMapFilter
{
public:
	AVM1DisplacementMapFilter(ASWorker* wrk,Class_base* c);
	static void sinit(Class_base* c);
};

class AVM1DropShadowFilter: public DropShadowFilter
{
public:
	AVM1DropShadowFilter(ASWorker* wrk,Class_base* c);
	AVM1DropShadowFilter(ASWorker* wrk,Class_base* c,const DROPSHADOWFILTER& filter);
	static void sinit(Class_base* c);
};

class AVM1GlowFilter: public GlowFilter
{
public:
	AVM1GlowFilter(ASWorker* wrk,Class_base* c);
	AVM1GlowFilter(ASWorker* wrk,Class_base* c,const GLOWFILTER& filter);
	static void sinit(Class_base* c);
};

class AVM1GradientGlowFilter: public GradientGlowFilter
{
public:
	AVM1GradientGlowFilter(ASWorker* wrk,Class_base* c);
	AVM1GradientGlowFilter(ASWorker* wrk,Class_base* c, const GRADIENTGLOWFILTER& filter);
	static void sinit(Class_base* c);
};

class AVM1GradientBevelFilter: public GradientBevelFilter
{
public:
	AVM1GradientBevelFilter(ASWorker* wrk,Class_base* c);
	AVM1GradientBevelFilter(ASWorker* wrk,Class_base* c, const GRADIENTBEVELFILTER& filter);
	static void sinit(Class_base* c);
};

}
#endif // SCRIPTING_AVM1_AVM1FILTER_H
