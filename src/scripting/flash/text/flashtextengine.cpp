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

#include "scripting/abc.h"
#include "scripting/flash/errors/flasherrors.h"
#include "scripting/flash/display/RootMovieClip.h"
#include "scripting/flash/text/flashtextengine.h"
#include "scripting/flash/text/flashtext.h"
#include "scripting/flash/geom/Rectangle.h"
#include "scripting/toplevel/Number.h"
#include "scripting/toplevel/Integer.h"
#include "scripting/toplevel/UInteger.h"
#include "scripting/class.h"
#include "scripting/toplevel/Vector.h"
#include "scripting/argconv.h"
#include "parsing/tags.h"
#include "swf.h"
#include "platforms/engineutils.h"
#include "backends/cachedsurface.h"

#define MAX_LINE_WIDTH 1000000

using namespace std;
using namespace lightspark;

extern void nanoVGgetTextMetrics(SystemState* sys, int nanoVGFontID, float fontSize,float& ascent, float& descent);
extern void nanoVGSetupFont(SystemState* sys, TextData& tData);

ContentElement::ContentElement(ASWorker* wrk, Class_base* c)
	:ASObject(wrk,c,T_OBJECT,SUBTYPE_CONTENTELEMENT)
	,textBlockBeginIndex(-1)
	,textBlock(asAtomHandler::nullAtom)
{
}

void ContentElement::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructorNotInstantiatable, CLASS_SEALED);
	c->isReusable=true;
	REGISTER_GETTER_RESULTTYPE(c,rawText,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,textRotation,ASString);
	REGISTER_GETTER_SETTER(c,elementFormat);
	REGISTER_GETTER_RESULTTYPE(c,groupElement,GroupElement);
	REGISTER_GETTER_RESULTTYPE(c,textBlockBeginIndex,Integer);
	REGISTER_GETTER_RESULTTYPE(c,textBlock,TextBlock);

	c->setVariableAtomByQName("GRAPHIC_ELEMENT",nsNameAndKind(),asAtomHandler::fromUInt(0xFDEF),CONSTANT_TRAIT);
}

void ContentElement::finalize()
{
	ASObject::finalize();
	textBlockBeginIndex=-1;
	elementFormat.reset();
	groupElement.reset();
	ASATOM_REMOVESTOREDMEMBER(textBlock);
	textBlock=asAtomHandler::nullAtom;
}

bool ContentElement::destruct()
{
	textBlockBeginIndex=-1;
	elementFormat.reset();
	groupElement.reset();
	rawText.clear();
	ASATOM_REMOVESTOREDMEMBER(textBlock);
	textBlock=asAtomHandler::nullAtom;
	return ASObject::destruct();
}

void ContentElement::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	ASObject::prepareShutdown();

	if (elementFormat)
		elementFormat->prepareShutdown();
	if (groupElement)
		groupElement->prepareShutdown();
	ASATOM_PREPARESHUTDOWN(textBlock);
}

bool ContentElement::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = ASObject::countCylicMemberReferences(gcstate);
	if (elementFormat)
		ret = elementFormat->countAllCylicMemberReferences(gcstate) || ret;
	if (groupElement)
		ret = groupElement->countAllCylicMemberReferences(gcstate) || ret;
	ASObject* o = asAtomHandler::getObject(textBlock);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}
ASFUNCTIONBODY_GETTER_SETTER(ContentElement,elementFormat)
ASFUNCTIONBODY_GETTER(ContentElement,rawText)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ContentElement,textRotation)
ASFUNCTIONBODY_GETTER(ContentElement,groupElement)
ASFUNCTIONBODY_GETTER(ContentElement,textBlockBeginIndex)
ASFUNCTIONBODY_GETTER(ContentElement,textBlock)


ElementFormat::ElementFormat(ASWorker* wrk, Class_base *c): ASObject(wrk,c,T_OBJECT,SUBTYPE_ELEMENTFORMAT),
	alignmentBaseline("useDominantBaseline"),
	alpha(1.0),
	baselineShift(0.0),
	breakOpportunity("auto"),
	color(0x000000),
	digitCase("default"),
	digitWidth("default"),
	dominantBaseline("roman"),
	fontDescription(NULL),
	fontSize(12.0),
	kerning("on"),
	ligatureLevel("common"),
	locale("en"),
	locked(false),
	textRotation("auto"),
	trackingLeft(0.0),
	trackingRight(0.0),
	typographicCase("default")
{
	
}

void ElementFormat::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_FINAL | CLASS_SEALED);
	c->isReusable=true;
	c->setVariableAtomByQName("GRAPHIC_ELEMENT",nsNameAndKind(),asAtomHandler::fromUInt((uint32_t)0xFDEF),CONSTANT_TRAIT);
	c->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(_clone,0,Class<ElementFormat>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getFontMetrics","",c->getSystemState()->getBuiltinFunction(getFontMetrics,0,Class<FontMetrics>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);


	REGISTER_GETTER_SETTER_RESULTTYPE(c,alignmentBaseline,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,alpha,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,baselineShift,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,breakOpportunity,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,color,UInteger);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,digitCase,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,digitWidth,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,dominantBaseline,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,fontDescription,FontDescription);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,fontSize,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,kerning,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,ligatureLevel,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,locale,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,locked,Boolean);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,textRotation,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,trackingLeft,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,trackingRight,Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c,typographicCase,ASString);
}

void ElementFormat::finalize()
{
	ASObject::finalize();
	fontDescription.reset();
}

bool ElementFormat::destruct()
{
	alignmentBaseline= "useDominantBaseline";
	alpha = 1.0;
	baselineShift = 0.0;
	breakOpportunity = "auto";
	color = 0x000000;
	digitCase = "default";
	digitWidth = "default";
	dominantBaseline = "roman";
	fontSize = 12.0;
	kerning = "on";
	ligatureLevel = "common";
	locale = "en";
	locked = false;
	textRotation = "auto";
	trackingLeft = 0.0;
	trackingRight = 0.0;
	typographicCase = "default";
	fontDescription.reset();
	return ASObject::destruct();
}

void ElementFormat::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	ASObject::prepareShutdown();
	
	if (fontDescription)
		fontDescription->prepareShutdown();
}

bool ElementFormat::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = ASObject::countCylicMemberReferences(gcstate);
	if (fontDescription)
		ret = fontDescription->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,alignmentBaseline)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,alpha)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,baselineShift)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,breakOpportunity)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,color)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,digitCase)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,digitWidth)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,dominantBaseline)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,fontDescription)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,fontSize)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,kerning)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,ligatureLevel)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,locale)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,locked)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,textRotation)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,trackingLeft)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,trackingRight)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(ElementFormat,typographicCase)

ASFUNCTIONBODY_ATOM(ElementFormat,_constructor)
{
	ElementFormat* th=asAtomHandler::as<ElementFormat>(obj);
	ARG_CHECK(ARG_UNPACK(th->fontDescription, NullRef)(th->fontSize, 12.0)(th->color, 0x000000) (th->alpha, 1.0)(th->textRotation, "auto")
			(th->dominantBaseline, "roman") (th->alignmentBaseline, "useDominantBaseline") (th->baselineShift, 0.0)(th->kerning, "on")
			(th->trackingRight, 0.0)(th->trackingLeft, 0.0)(th->locale, "en")(th->breakOpportunity, "auto")(th->digitCase, "default")
			(th->digitWidth, "default")(th->ligatureLevel, "common")(th->typographicCase, "default"));
}
ASFUNCTIONBODY_ATOM(ElementFormat, _clone)
{
	ElementFormat* th=asAtomHandler::as<ElementFormat>(obj);

	ElementFormat* newformat = Class<ElementFormat>::getInstanceSNoArgs(wrk);
	newformat->fontDescription = th->fontDescription;
	newformat->fontSize = th->fontSize;
	newformat->color = th->color;
	newformat->alpha = th->alpha;
	newformat->textRotation = th->textRotation;
	newformat->dominantBaseline = th->dominantBaseline;
	newformat->alignmentBaseline = th->alignmentBaseline;
	newformat->baselineShift = th->baselineShift;
	newformat->kerning = th->kerning;
	newformat->trackingRight = th->trackingRight;
	newformat->trackingLeft = th->trackingLeft;
	newformat->locale = th->locale;
	newformat->breakOpportunity = th->breakOpportunity;
	newformat->digitCase = th->digitCase;
	newformat->digitWidth = th->digitWidth;
	newformat->ligatureLevel = th->ligatureLevel;
	newformat->typographicCase = th->typographicCase;
	newformat->locked = false;
	ret = asAtomHandler::fromObject(newformat);
}
ASFUNCTIONBODY_ATOM(ElementFormat, getFontMetrics)
{
	ElementFormat* th=asAtomHandler::as<ElementFormat>(obj);
	FontMetrics* fm = Class<FontMetrics>::getInstanceSNoArgs(wrk);
	Rectangle* rc = Class<Rectangle>::getInstanceSNoArgs(wrk);
	LOG(LOG_NOT_IMPLEMENTED,"ElementFormat.getFontMetrics does not fill all properties");
	if (th->fontDescription)
	{
		float ascent=0,descent=0;
		th->fontDescription->getAscentAndDescent(th->fontSize,ascent,descent);
		rc->x = 0;
		rc->y = -ascent/TWIPS_FACTOR;
		rc->width = th->fontSize;
		rc->height = (ascent+descent)/TWIPS_FACTOR;
	}
	fm->emBox =_MR(rc);
	ret = asAtomHandler::fromObjectNoPrimitive(fm);
}
void ElementFormat::fillFormat(FormatText& format)
{
	if (this->fontDescription)
		format.font = getSystemState()->getUniqueStringId(this->fontDescription->fontName);
	format.fontSize = this->fontSize;
}

void FontLookup::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("DEVICE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"device"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("EMBEDDED_CFF",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"embeddedCFF"),CONSTANT_TRAIT);
}

FontDescription::FontDescription(ASWorker* wrk, Class_base* c)
	:ASObject(wrk,c,T_OBJECT,SUBTYPE_FONTDESCRIPTION)
	,cffHinting("horizontalStem")
	,fontLookup("device")
	,fontPosture("normal")
	,fontWeight("normal")
	,locked(false)
	,renderingMode("cff")
	,fontName("_serif")
{
	embeddedfont = ABCVm::getCurrentApplicationDomain(wrk->currentCallContext)->getEmbeddedFont(fontName);
}

void FontDescription::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_FINAL | CLASS_SEALED);
	c->isReusable = true;
	c->setDeclaredMethodByQName("clone","",c->getSystemState()->getBuiltinFunction(_clone),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("isFontCompatible","",c->getSystemState()->getBuiltinFunction(isFontCompatible),NORMAL_METHOD,false);

    c->setDeclaredMethodByQName("fontName","",c->getSystemState()->getBuiltinFunction(_getFontName),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("fontName","",c->getSystemState()->getBuiltinFunction(_setFontName),SETTER_METHOD,true);

    c->setDeclaredMethodByQName("fontWeight","",c->getSystemState()->getBuiltinFunction(_getFontWeight),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("fontWeight","",c->getSystemState()->getBuiltinFunction(_setFontWeight),SETTER_METHOD,true);

    c->setDeclaredMethodByQName("fontPosture","",c->getSystemState()->getBuiltinFunction(_getFontPosture),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("fontPosture","",c->getSystemState()->getBuiltinFunction(_setFontPosture),SETTER_METHOD,true);

    c->setDeclaredMethodByQName("fontLookup","",c->getSystemState()->getBuiltinFunction(_getFontLookup),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("fontLookup","",c->getSystemState()->getBuiltinFunction(_setFontLookup),SETTER_METHOD,true);

    c->setDeclaredMethodByQName("renderingMode","",c->getSystemState()->getBuiltinFunction(_getRenderingMode),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("renderingMode","",c->getSystemState()->getBuiltinFunction(_setRenderingMode),SETTER_METHOD,true);

    c->setDeclaredMethodByQName("cffHinting","",c->getSystemState()->getBuiltinFunction(_getCffHinting),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("cffHinting","",c->getSystemState()->getBuiltinFunction(_setCffHinting),SETTER_METHOD,true);

    c->setDeclaredMethodByQName("locked","",c->getSystemState()->getBuiltinFunction(_getLocked),GETTER_METHOD,true);
    c->setDeclaredMethodByQName("locked","",c->getSystemState()->getBuiltinFunction(_setLocked),SETTER_METHOD,true);
}

bool FontDescription::destruct()
{
	cffHinting = "horizontalStem";
	fontLookup = "device";
	fontName = "_serif";
	fontPosture = "normal";
	fontWeight = "normal";
	locked = false;
	renderingMode = "cff";
	return destructIntern();
}

ASFUNCTIONBODY_ATOM(FontDescription,_constructor)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ARG_CHECK(ARG_UNPACK(th->fontName, "_serif")(th->fontWeight, "normal")(th->fontPosture, "normal")(th->fontLookup, "device")(th->renderingMode, "cff")(th->cffHinting, "horizontalStem"));
}

ASFUNCTIONBODY_ATOM(FontDescription, _clone)
{
	FontDescription* th=asAtomHandler::as<FontDescription>(obj);

	FontDescription* newfontdescription = Class<FontDescription>::getInstanceS(wrk);
	newfontdescription->cffHinting = th->cffHinting;
	newfontdescription->fontLookup = th->fontLookup;
	newfontdescription->fontName = th->fontName;
	newfontdescription->fontPosture = th->fontPosture;
	newfontdescription->fontWeight = th->fontWeight;
	newfontdescription->renderingMode = th->renderingMode;
	newfontdescription->locked = false;
	ret = asAtomHandler::fromObject(newfontdescription);
}

ASFUNCTIONBODY_ATOM(FontDescription, isFontCompatible)
{
	tiny_string fontName;
	tiny_string fontWeight;
	tiny_string fontPosture;
	ARG_CHECK(ARG_UNPACK(fontName)(fontWeight)(fontPosture));
	bool italic = false;
	bool bold = false;
	if (fontWeight == "bold")
		bold = true;
	else if (fontWeight != "normal")
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"fontWeight");
		return;
	}
	if (fontPosture == "italic")
		italic = true;
	else if (fontPosture != "normal")
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"fontPosture");
		return;
	}
	tiny_string fontStyle = bold ? (italic ? "boldItalic" : "bold") : (italic ? "italic" : "regular");
	
	bool foundCompatibleFont = false;
	wrk->getSystemState()->forEachEmbeddedFont([&](ASFont* f)
	{
		foundCompatibleFont |=
		(
			f->fontName == fontName &&
			f->fontType == "embeddedCFF" &&
			f->fontStyle == fontStyle
		);
	});
	asAtomHandler::setBool(ret, foundCompatibleFont);
}

ASFUNCTIONBODY_ATOM(FontDescription,isDeviceFontCompatible)
{
	// Similar to isFontCompatible but without embeddedCFF check.

	tiny_string fontName;
	tiny_string fontWeight;
	tiny_string fontPosture;
	ARG_CHECK(ARG_UNPACK(fontName)(fontWeight)(fontPosture));
	bool italic = false;
	bool bold = false;
	if (fontWeight == "bold")
		bold = true;
	else if (fontWeight != "normal")
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"fontWeight");
		return;
	}
	if (fontPosture == "italic")
		italic = true;
	else if (fontPosture != "normal")
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"fontPosture");
		return;
	}
	tiny_string fontStyle = bold ? (italic ? "boldItalic" : "bold") : (italic ? "italic" : "regular");
	bool foundCompatibleFont = false;
	wrk->getSystemState()->forEachEmbeddedFont([&](ASFont* f)
	{
		foundCompatibleFont |=
		(
			f->fontName == fontName &&
			f->fontStyle == fontStyle
		);
	});
	asAtomHandler::setBool(ret, foundCompatibleFont);
}

ASFUNCTIONBODY_ATOM(FontDescription,_getLocked)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromBool(th->locked);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setLocked)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        bool value;
        ARG_CHECK(ARG_UNPACK(value));
        th->locked = value;
    }
    else
    {
        createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
    }
}

ASFUNCTIONBODY_ATOM(FontDescription,_getFontName)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromString(wrk->getSystemState(),th->fontName);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setFontName)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        tiny_string value;
        ARG_CHECK(ARG_UNPACK(value));
        th->fontName = value;
    }
	else
	{
		createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
	}
}

ASFUNCTIONBODY_ATOM(FontDescription,_getFontWeight)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromString(wrk->getSystemState(),th->fontWeight);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setFontWeight)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        tiny_string value;
        ARG_CHECK(ARG_UNPACK(value));
		if (value != "bold" && value != "normal")
		{
			createError<ArgumentError>(wrk,kInvalidEnumError, "fontWeight");
			return;
		}
        th->fontWeight = value;
    }
	else
	{
		createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
	}
}

ASFUNCTIONBODY_ATOM(FontDescription,_getFontPosture)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromString(wrk->getSystemState(),th->fontPosture);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setFontPosture)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        tiny_string value;
        ARG_CHECK(ARG_UNPACK(value));
		if (value != "italic" && value != "normal")
		{
			createError<ArgumentError>(wrk,kInvalidEnumError, "fontPosture");
			return;
		}
        th->fontPosture = value;
    }
	else
	{
		createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
	}
}

ASFUNCTIONBODY_ATOM(FontDescription,_getFontLookup)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromString(wrk->getSystemState(),th->fontLookup);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setFontLookup)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        tiny_string value;
        ARG_CHECK(ARG_UNPACK(value));
		if (value != "device" && value != "embeddedCFF")
		{
			createError<ArgumentError>(wrk,kInvalidEnumError, "fontLookup");
			return;
		}
        th->fontLookup = value;
    }
	else
	{
		createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
	}
}

ASFUNCTIONBODY_ATOM(FontDescription,_getRenderingMode)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromString(wrk->getSystemState(),th->renderingMode);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setRenderingMode)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        tiny_string value;
        ARG_CHECK(ARG_UNPACK(value));
		if (value != "cff" && value != "normal")
		{
			createError<ArgumentError>(wrk,kInvalidEnumError, "renderingMode");
			return;
		}
        th->renderingMode = value;
    }
	else
	{
		createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
	}
}

void FontDescription::getAscentAndDescent(float fontSize,float& ascent, float& descent)
{
	if (embeddedfont)
	{
		ascent = embeddedfont->getAscent()*fontSize;
		descent = embeddedfont->getDescent()*fontSize;
	}
	else
	{
		TextData tData;
		tData.fontname = getSystemState()->getUniqueStringId(this->fontName);
		tData.fontSize = fontSize;
		tData.isBold = this->fontWeight == "bold";
		tData.isItalic = this->fontPosture == "italic";
		nanoVGSetupFont(getSystemState(),tData);
		nanoVGgetTextMetrics(getSystemState(), tData.nanoVGFontID, fontSize,ascent,descent);
	}
}

ASFUNCTIONBODY_ATOM(FontDescription,_getCffHinting)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    ret = asAtomHandler::fromString(wrk->getSystemState(),th->cffHinting);
}

ASFUNCTIONBODY_ATOM(FontDescription,_setCffHinting)
{
    FontDescription* th=asAtomHandler::as<FontDescription>(obj);
    if (!th->locked)
    {
        tiny_string value;
        ARG_CHECK(ARG_UNPACK(value));
		if (value != "horizontalStem" && value != "none")
		{
			createError<ArgumentError>(wrk,kInvalidEnumError, "cffHinting");
			return;
		}
        th->cffHinting = value;
    }
	else
	{
		createError<ArgumentError>(wrk,kCantInstantiateError, "The FontDescription object is locked and cannot be modified.");
	}
}

void FontPosture::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("ITALIC",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"italic"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NORMAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"normal"),CONSTANT_TRAIT);
}
void FontWeight::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("BOLD",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"bold"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NORMAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"normal"),CONSTANT_TRAIT);
}

FontMetrics::FontMetrics(ASWorker* wrk, Class_base* c):ASObject(wrk,c)
{
}

void FontMetrics::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject,_constructor, CLASS_FINAL);
}
ASFUNCTIONBODY_ATOM(FontMetrics,_constructor)
{
	//FontMetrics* th=static_cast<FontMetrics*>(obj);
	LOG(LOG_NOT_IMPLEMENTED, "FontMetrics is a stub");
}

void Kerning::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("AUTO",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"auto"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("OFF",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"off"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ON",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"on"),CONSTANT_TRAIT);
}

void LineJustification::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("ALL_BUT_LAST",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"allButLast"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ALL_BUT_MANDATORY_BREAK",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"allButMandatoryBreak"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ALL_INCLUDING_LAST",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"allIncludingLast"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("UNJUSTIFIED",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"unjustified"),CONSTANT_TRAIT);
}
void TextBaseline::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("ASCENT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"ascent"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("DESCENT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"descent"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("IDEOGRAPHIC_BOTTOM",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"ideographicBottom"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("IDEOGRAPHIC_CENTER",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"ideographicCenter"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("IDEOGRAPHIC_TOP",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"ideographicTop"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ROMAN",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"roman"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("USE_DOMINANT_BASELINE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"useDominantBaseline"),CONSTANT_TRAIT);
}

void TextJustifier::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, 0);
}
ASFUNCTIONBODY_ATOM(TextJustifier,_constructor)
{
	createError<ArgumentError>(wrk,kCantInstantiateError, "TextJustifier cannot be instantiated");
}
void SpaceJustifier::sinit(Class_base* c)
{
	CLASS_SETUP(c, TextJustifier, _constructor, CLASS_FINAL);
}
ASFUNCTIONBODY_ATOM(SpaceJustifier,_constructor)
{
	//SpaceJustifier* th=static_cast<SpaceJustifier*>(obj);
	LOG(LOG_NOT_IMPLEMENTED, "SpaceJustifier is a stub");
}
void EastAsianJustifier::sinit(Class_base* c)
{
	CLASS_SETUP(c, TextJustifier, _constructor, CLASS_FINAL);
}
ASFUNCTIONBODY_ATOM(EastAsianJustifier,_constructor)
{
	//EastAsianJustifier* th=static_cast<EastAsianJustifier*>(obj);
	LOG(LOG_NOT_IMPLEMENTED, "EastAsianJustifier is a stub");
}


TextBlock::TextBlock(ASWorker* wrk, Class_base *c)
	:ASObject(wrk,c,T_OBJECT,SUBTYPE_TEXTBLOCK)
	,applyNonLinearFontScaling(true)
	,baselineFontSize(12)
	,baselineZero("roman")
	,bidiLevel(0)
	,content(asAtomHandler::nullAtom)
	,firstInvalidLine(asAtomHandler::nullAtom)
	,firstLine(asAtomHandler::nullAtom)
	,lastLine(asAtomHandler::nullAtom)
	,lineRotation("rotate0")
	,userData(asAtomHandler::nullAtom)
{
}

void TextBlock::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_FINAL | CLASS_SEALED);
	c->isReusable=true;
	c->setDeclaredMethodByQName("createTextLine","",c->getSystemState()->getBuiltinFunction(createTextLine,0,Class<TextLine>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("recreateTextLine","",c->getSystemState()->getBuiltinFunction(recreateTextLine,0,Class<TextLine>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("releaseLines","",c->getSystemState()->getBuiltinFunction(releaseLines),NORMAL_METHOD,true);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, applyNonLinearFontScaling, Boolean);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, baselineFontDescription, FontDescription);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, baselineFontSize, Number);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, baselineZero, ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, bidiLevel, Integer);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, content, ContentElement);
	REGISTER_GETTER_RESULTTYPE(c, firstInvalidLine, TextLine);
	REGISTER_GETTER_RESULTTYPE(c, firstLine, TextLine);
	REGISTER_GETTER_RESULTTYPE(c, lastLine, TextLine);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, lineRotation, ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, textJustifier, TextJustifier);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, tabStops, Vector);
	REGISTER_GETTER_RESULTTYPE(c, textLineCreationResult, ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, userData, ASObject);
}

void TextBlock::finalize()
{
	baselineFontDescription.reset();
	ASATOM_REMOVESTOREDMEMBER(content);
	content = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(firstInvalidLine);
	firstInvalidLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(firstLine);
	firstLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(lastLine);
	lastLine = asAtomHandler::nullAtom;
	textJustifier.reset();
	tabStops.reset();
	ASATOM_REMOVESTOREDMEMBER(userData);
	userData = asAtomHandler::nullAtom;
}

bool TextBlock::destruct()
{
	applyNonLinearFontScaling=false;
	baselineFontDescription.reset();
	baselineFontSize=12;
	baselineZero="roman";
	bidiLevel=0;
	ASATOM_REMOVESTOREDMEMBER(content);
	content = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(firstInvalidLine);
	firstInvalidLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(firstLine);
	firstLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(lastLine);
	lastLine = asAtomHandler::nullAtom;
	lineRotation="rotate0";
	textJustifier.reset();
	tabStops.reset();
	textLineCreationResult="";
	ASATOM_REMOVESTOREDMEMBER(userData);
	userData = asAtomHandler::nullAtom;
	return ASObject::destruct();
}

void TextBlock::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	ASObject::prepareShutdown();

	ASATOM_PREPARESHUTDOWN(content);
	ASATOM_PREPARESHUTDOWN(firstInvalidLine);
	ASATOM_PREPARESHUTDOWN(firstLine);
	ASATOM_PREPARESHUTDOWN(lastLine);
	ASATOM_PREPARESHUTDOWN(userData);
}

bool TextBlock::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = ASObject::countCylicMemberReferences(gcstate);
	ASObject* o;
	o = asAtomHandler::getObject(content);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(firstInvalidLine);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(firstLine);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(lastLine);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(userData);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}


ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, applyNonLinearFontScaling)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, baselineFontDescription)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, baselineFontSize)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, baselineZero)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, bidiLevel)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE_CB(TextBlock, content,asAtomHandler::nullAtom,setcontent_cb)
ASFUNCTIONBODY_GETTER_NOT_IMPLEMENTED(TextBlock, firstInvalidLine )
ASFUNCTIONBODY_GETTER(TextBlock, firstLine)
ASFUNCTIONBODY_GETTER(TextBlock, lastLine)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, lineRotation)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, textJustifier)
ASFUNCTIONBODY_GETTER_SETTER_NOT_IMPLEMENTED(TextBlock, tabStops)
ASFUNCTIONBODY_GETTER_NOT_IMPLEMENTED(TextBlock, textLineCreationResult)
ASFUNCTIONBODY_GETTER_SETTER(TextBlock, userData)

ASFUNCTIONBODY_ATOM(TextBlock,_constructor)
{
	TextBlock* th=asAtomHandler::as<TextBlock>(obj);
	ARG_CHECK(ARG_UNPACK (th->content, asAtomHandler::nullAtom));
	if (!asAtomHandler::isNull(th->content) && !asAtomHandler::is<ContentElement>(th->content))
	{
		createError<ArgumentError>(wrk,kCheckTypeFailedError,
								   asAtomHandler::getClass(obj,wrk->getSystemState())->getQualifiedClassName(),
								   "ContentElement");
	}

	if (argslen > 1)
		LOG(LOG_NOT_IMPLEMENTED, "TextBlock constructor ignores some parameters");
}

void TextBlock::setcontent_cb(asAtom oldvalue)
{
	if (!asAtomHandler::isNull(content) && !asAtomHandler::is<ContentElement>(content))
	{
		createError<ArgumentError>(getInstanceWorker(),kCheckTypeFailedError,
								   asAtomHandler::getClass(content,getSystemState())->getQualifiedClassName(),
								   "ContentElement");
		ASATOM_DECREF(content);
		content=oldvalue;
		return;
	}
	ASObject* oldcontent = asAtomHandler::getObject(oldvalue);
	if (oldcontent && oldcontent->is<ContentElement>())
	{
		ASATOM_REMOVESTOREDMEMBER(oldcontent->as<ContentElement>()->textBlock);
		oldcontent->as<ContentElement>()->textBlock = asAtomHandler::nullAtom;
	}
	ASObject* newcontent = asAtomHandler::getObject(content);
	if (newcontent)
	{
		newcontent->as<ContentElement>()->textBlock = asAtomHandler::fromObjectNoPrimitive(this);
		ASATOM_ADDSTOREDMEMBER(newcontent->as<ContentElement>()->textBlock);
	}
	ASObject* line = asAtomHandler::getObject(this->firstLine);
	while (line)
	{
		line->as<TextLine>()->validity="invalid";
		line = asAtomHandler::getObject(line->as<TextLine>()->nextLine);
	}
}
ASFUNCTIONBODY_ATOM(TextBlock, createTextLine)
{
	TextBlock* th=asAtomHandler::as<TextBlock>(obj);
	_NR<TextLine> previousLine;
	int32_t width;
	number_t lineOffset;
	bool fitSomething;
	ARG_CHECK(ARG_UNPACK (previousLine, NullRef) (width, MAX_LINE_WIDTH) (lineOffset, 0.0) (fitSomething, false));

	if (lineOffset != 0.0)
		LOG(LOG_NOT_IMPLEMENTED, "TextBlock::createTextLine ignores parameter lineOffset");

	if (!fitSomething && ((width < 0) || (width > MAX_LINE_WIDTH)))
	{
		createError<ArgumentError>(wrk,kOutOfRangeError,"Invalid width");
		return;
	}

	if (asAtomHandler::isNull(th->content))
	{
		asAtomHandler::setNull(ret);
		return;
	}
	if (!asAtomHandler::is<TextElement>(th->content)
		&& !asAtomHandler::is<GroupElement>(th->content))
	{
		LOG(LOG_NOT_IMPLEMENTED,"TextBlock.createTextLine support for content not yet implemented:"<<asAtomHandler::toDebugString(th->content));
		asAtomHandler::setNull(ret);
		return;
	}
	if (asAtomHandler::as<ContentElement>(th->content)->isEmpty())
	{
		asAtomHandler::setNull(ret);
		return;
	}
	TextLine* textLine = Class<TextLine>::getInstanceS(wrk, th);
	if (!asAtomHandler::as<ContentElement>(th->content)->fillTextLine(textLine, fitSomething, previousLine))
	{
		textLine->decRef();
		// it's not in the specs but it seems that we have to return null if we are at the end of the content
		asAtomHandler::setNull(ret);
		th->textLineCreationResult="complete";
		return;
	}
	if (width < (int)textLine->textWidth)
	{
		textLine->decRef();
		th->textLineCreationResult="insufficientWidth";
		asAtomHandler::setNull(ret);
		return;
	}
	textLine->checkEmbeddedFont(textLine);
	textLine->previousLine = previousLine.isNull() ? asAtomHandler::nullAtom : asAtomHandler::fromObject(previousLine.getPtr());
	ASATOM_ADDSTOREDMEMBER(textLine->previousLine);
		

	// Set baseline font
	textLine->fontname = th->getSystemState()->getUniqueStringId(th->baselineZero);

	// Set font from FontDescription in TextBlock if possible
 	if (!th->baselineFontDescription.isNull())
	{
		textLine->fontname = th->getSystemState()->getUniqueStringId(th->baselineFontDescription->fontName);
	}

	// Set font from FontDescription in TextElement if possible
	auto elementFormat = asAtomHandler::as<TextElement>(th->content)->elementFormat;
	if (!elementFormat.isNull() &&
		!elementFormat->fontDescription.isNull()   )
	{
		textLine->fontname = th->getSystemState()->getUniqueStringId(asAtomHandler::as<TextElement>(th->content)->elementFormat->fontDescription->fontName);
	}

	textLine->specifiedWidth = width;
	textLine->updateSizes();
	textLine->width = textLine->textWidth;
	
	if (previousLine.isNull())
	{
		th->firstLine = asAtomHandler::fromObjectNoPrimitive(textLine);
		ASATOM_ADDSTOREDMEMBER(th->firstLine);
		if (asAtomHandler::isNull(th->lastLine))
		{
			th->lastLine = asAtomHandler::fromObjectNoPrimitive(textLine);
			ASATOM_ADDSTOREDMEMBER(th->lastLine);
		}
	}
	else
	{
		if (asAtomHandler::getObject(th->lastLine) == previousLine.getPtr())
		{
			ASATOM_REMOVESTOREDMEMBER(th->lastLine);
			th->lastLine = asAtomHandler::fromObjectNoPrimitive(textLine);
			ASATOM_ADDSTOREDMEMBER(th->lastLine);
		}
		ASATOM_REMOVESTOREDMEMBER(previousLine->nextLine);
		previousLine->nextLine = asAtomHandler::fromObjectNoPrimitive(textLine);
		ASATOM_ADDSTOREDMEMBER(previousLine->nextLine);
	}
	th->textLineCreationResult="success";
	ret = asAtomHandler::fromObject(textLine);
}
ASFUNCTIONBODY_ATOM(TextBlock, recreateTextLine)
{
	TextBlock* th=asAtomHandler::as<TextBlock>(obj);
	_NR<TextLine> previousLine;
	_NR<TextLine> textLine;
	int32_t width;
	number_t lineOffset;
	bool fitSomething;
	ARG_CHECK(ARG_UNPACK (textLine) (previousLine, NullRef) (width, MAX_LINE_WIDTH) (lineOffset, 0.0) (fitSomething, false));

	if (lineOffset != 0.0)
		LOG(LOG_NOT_IMPLEMENTED, "TextBlock::recreateTextLine ignores parameter lineOffset");

	if (asAtomHandler::isNull(th->content))
	{
		asAtomHandler::setNull(ret);
		return;
	}
	if (!asAtomHandler::is<TextElement>(th->content))
	{
		LOG(LOG_NOT_IMPLEMENTED,"TextBlock.recreateTextLine support for content other than TextElement not yet implemented:"<<asAtomHandler::toDebugString(th->content));
		asAtomHandler::setNull(ret);
		return;
	}
	if (asAtomHandler::isNull(asAtomHandler::as<TextElement>(th->content)->text))
	{
		asAtomHandler::setNull(ret);
		return;
	}
	if (!fitSomething && ((width < 0) || (width > MAX_LINE_WIDTH)))
	{
		createError<ArgumentError>(wrk,kOutOfRangeError,"Invalid width");
		return;
	}

	if (textLine.isNull())
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"textLine");
		return;
	}
	if (textLine == previousLine)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"previousLine");
		return;
	}
	if (!previousLine.isNull() && th != asAtomHandler::getObject(previousLine->textBlock))
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"previousLine");
		return;
	}
	if (!asAtomHandler::as<ContentElement>(th->content)->fillTextLine(textLine.getPtr(), fitSomething, previousLine))
	{
		// it's not in the specs but it seems that we have to return null if we are at the end of the content
		asAtomHandler::setNull(ret);
		th->textLineCreationResult="complete";
		return;
	}
	
	textLine->specifiedWidth = width;
	ASATOM_REMOVESTOREDMEMBER(textLine->previousLine);
	if (previousLine.isNull())
		textLine->previousLine = asAtomHandler::nullAtom;
	else
		textLine->previousLine = asAtomHandler::fromObjectNoPrimitive(previousLine.getPtr());
	ASATOM_ADDSTOREDMEMBER(textLine->previousLine);
	textLine->updateSizes();
	textLine->width = textLine->textWidth;
	ASATOM_REMOVESTOREDMEMBER(textLine->textBlock);
	textLine->textBlock= asAtomHandler::fromObjectNoPrimitive(th);
	ASATOM_ADDSTOREDMEMBER(textLine->textBlock);
	if (width < (int)textLine->textWidth)
	{
		th->textLineCreationResult="insufficientWidth";
		asAtomHandler::setNull(ret);
		return;
	}
	if (previousLine.isNull())
	{
		ASATOM_REMOVESTOREDMEMBER(th->firstLine);
		th->firstLine = asAtomHandler::fromObjectNoPrimitive(textLine.getPtr());
		ASATOM_ADDSTOREDMEMBER(th->firstLine);
		if (asAtomHandler::isNull(th->lastLine))
		{
			th->lastLine = asAtomHandler::fromObjectNoPrimitive(textLine.getPtr());
			ASATOM_ADDSTOREDMEMBER(th->lastLine);
		}
	}
	else
	{
		if (asAtomHandler::getObject(th->lastLine) == previousLine.getPtr())
		{
			ASATOM_REMOVESTOREDMEMBER(th->lastLine);
			th->lastLine = asAtomHandler::fromObjectNoPrimitive(textLine.getPtr());
			ASATOM_ADDSTOREDMEMBER(th->lastLine);
		}
		ASATOM_REMOVESTOREDMEMBER(previousLine->nextLine);
		previousLine->nextLine = asAtomHandler::fromObjectNoPrimitive(textLine.getPtr());
		ASATOM_ADDSTOREDMEMBER(previousLine->nextLine);
	}

	textLine->checkEmbeddedFont(textLine.getPtr());
	textLine->incRef();
	textLine->validity = "valid";
	
	th->textLineCreationResult="success";
	ret = asAtomHandler::fromObject(textLine.getPtr());
}

ASFUNCTIONBODY_ATOM(TextBlock, releaseLines)
{
	TextBlock* th=asAtomHandler::as<TextBlock>(obj);
	_NR<TextLine> firstLine;
	_NR<TextLine> lastLine;
	ARG_CHECK(ARG_UNPACK (firstLine) (lastLine));

	// TODO handle non TextElement Content
	if (asAtomHandler::isNull(th->content) || !asAtomHandler::is<TextElement>(th->content))
		return;
	if (firstLine.isNull())
	{
		createError<ArgumentError>(wrk,kNullPointerError,"firstLine");
		return;
	}
	if (!asAtomHandler::isNull(firstLine->textBlock) && asAtomHandler::getObject(firstLine->textBlock) != th)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"firstLine");
		return;
	}
	if (lastLine.isNull())
	{
		createError<ArgumentError>(wrk,kNullPointerError,"lastLine");
		return;
	}
	if (!asAtomHandler::isNull(lastLine->textBlock) && asAtomHandler::getObject(lastLine->textBlock) != th)
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"lastLine");
		return;
	}

	bool afterlast = false;
	if (asAtomHandler::getObject(th->firstLine) == firstLine.getPtr())
	{
		ASATOM_REMOVESTOREDMEMBER(th->firstLine);
		th->firstLine = lastLine->nextLine;
		ASATOM_ADDSTOREDMEMBER(th->firstLine);
	}
	if (asAtomHandler::getObject(th->lastLine) == lastLine.getPtr())
	{
		ASATOM_REMOVESTOREDMEMBER(th->lastLine);
		th->lastLine = lastLine->nextLine;
		ASATOM_ADDSTOREDMEMBER(th->lastLine);
	}

	while (!firstLine.isNull())
	{
		firstLine->validity = "invalid";
		asAtom tmpline = firstLine->nextLine;
		if (!afterlast)
		{
			if (!asAtomHandler::isNull(firstLine->previousLine))
			{
				ASATOM_REMOVESTOREDMEMBER(firstLine->previousLine);
				firstLine->previousLine = asAtomHandler::nullAtom;
			}
			ASATOM_REMOVESTOREDMEMBER(firstLine->textBlock);
			firstLine->textBlock = asAtomHandler::nullAtom;
			ASATOM_REMOVESTOREDMEMBER(firstLine->nextLine);
			firstLine->nextLine = asAtomHandler::nullAtom;
		}
		if (firstLine == lastLine)
			afterlast = true;
		if (asAtomHandler::isNull(tmpline))
			break;
		ASATOM_INCREF(tmpline);
		firstLine = _MR(asAtomHandler::as<TextLine>(tmpline));
	}
}

void TextElement::settext_cb(asAtom /*oldValue*/)
{
	rawText = asAtomHandler::isNull(text) ? "" : asAtomHandler::toString(text,getInstanceWorker());
}

void TextElement::sinit(Class_base* c)
{
	CLASS_SETUP(c, ContentElement, _constructor, CLASS_FINAL | CLASS_SEALED);
	c->isReusable=true;
	c->setDeclaredMethodByQName("replaceText","",c->getSystemState()->getBuiltinFunction(replaceText),NORMAL_METHOD,true);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, text, ASString);
}
void TextElement::finalize()
{
	ContentElement::finalize();
	ASATOM_REMOVESTOREDMEMBER(text);
	text = asAtomHandler::nullAtom;
}

bool TextElement::destruct()
{
	ASATOM_REMOVESTOREDMEMBER(text);
	text = asAtomHandler::nullAtom;
	return ContentElement::destruct();
}

void TextElement::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	ContentElement::prepareShutdown();

	ASObject* o = asAtomHandler::getObject(text);
	if (o)
		o->prepareShutdown();
}

bool TextElement::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = ContentElement::countCylicMemberReferences(gcstate);
	ASObject* o = asAtomHandler::getObject(text);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}

ASFUNCTIONBODY_GETTER_SETTER_CB(TextElement, text,settext_cb)

ASFUNCTIONBODY_ATOM(TextElement,_constructor)
{
	TextElement* th=asAtomHandler::as<TextElement>(obj);
	asAtom txtAtom = asAtomHandler::fromStringID(BUILTIN_STRINGS::EMPTY);
	ARG_CHECK(ARG_UNPACK (txtAtom, asAtomHandler::nullAtom)(th->elementFormat, NullRef));
	th->text = txtAtom;
	ASATOM_ADDSTOREDMEMBER(th->text);
}
ASFUNCTIONBODY_ATOM(TextElement, replaceText)
{
	TextElement* th=asAtomHandler::as<TextElement>(obj);
	int beginIndex;
	int endIndex;
	asAtom newtext = asAtomHandler::fromStringID(BUILTIN_STRINGS::EMPTY);
	ARG_CHECK(ARG_UNPACK (beginIndex)(endIndex)(newtext));
	
	tiny_string oldtext = asAtomHandler::isNull(th->text) ? "" : asAtomHandler::toString(th->text,wrk);
	if ((beginIndex < 0) || (endIndex < 0) || beginIndex > (int32_t)oldtext.numChars())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	if (beginIndex > endIndex)
	{
		int tmp = endIndex;
		endIndex = beginIndex;
		beginIndex = tmp;
	}
	if (asAtomHandler::isNull(th->text) || asAtomHandler::isNull(newtext) )
	{
		ASATOM_ADDSTOREDMEMBER(newtext);
		ASATOM_REMOVESTOREDMEMBER(th->text);
		th->text = newtext;
		th->rawText = asAtomHandler::isNull(newtext) ? "" : asAtomHandler::toString(newtext,wrk);
	}
	else
	{
		tiny_string s;
		if ( beginIndex > 0)
			s = oldtext.substr(0,(uint32_t)beginIndex);
		s += asAtomHandler::toString(newtext,wrk);
		if (endIndex < (int32_t)oldtext.numChars())
			s += oldtext.substr(endIndex,oldtext.numChars()-endIndex);
		th->text = asAtomHandler::fromString(wrk->getSystemState(),s);
		th->rawText = s;
	}
}

bool TextElement::fillTextLine(TextLine* textLine, bool fitSomething, _NR<TextLine> previousLine)
{
	tiny_string linetext = asAtomHandler::toString(text,getInstanceWorker());
	tiny_string fulltext = textLine->getText();
	FormatText format;
	if (elementFormat)
		elementFormat->fillFormat(format);
	uint32_t startpos = 0;
	if (previousLine)
		startpos += previousLine->textBlockBeginIndex + previousLine->getText().numChars();
	if (fulltext.numChars() + linetext.numChars() <= startpos)
		linetext.clear();
	else
		linetext = linetext.substr(startpos,linetext.numChars()-startpos);
	if (fitSomething && linetext.empty() && fulltext.empty())
		linetext = " ";
	textLine->appendText(linetext.raw_buf(),false,&format);
	textLine->textBlockBeginIndex = startpos;
	textLine->rawTextLength=textLine->getText().numChars();

	return textLine->rawTextLength>0;
}

GroupElement::GroupElement(ASWorker* wrk, Class_base* c)
	: ContentElement(wrk,c)
{
	subtype=SUBTYPE_GROUPELEMENT;
}

void GroupElement::sinit(Class_base* c)
{
	CLASS_SETUP(c, ContentElement, _constructor, CLASS_FINAL | CLASS_SEALED);
	c->isReusable=true;
	c->setDeclaredMethodByQName("getElementAt","",c->getSystemState()->getBuiltinFunction(getElementAt,1,Class<ContentElement>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("replaceElements","",c->getSystemState()->getBuiltinFunction(replaceElements),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("elementCount","",c->getSystemState()->getBuiltinFunction(getElementCount,0,Class<Integer>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("splitTextElement","",c->getSystemState()->getBuiltinFunction(splitTextElement,2,Class<TextElement>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);

}
void GroupElement::finalize()
{
	for (uint32_t i = 0; i < elements.size(); i++)
	{
		ContentElement* o = elements[i];
		if (o)
			o->removeStoredMember();
	}
	elements.clear();
	ContentElement::finalize();
}

bool GroupElement::destruct()
{
	for (uint32_t i = 0; i < elements.size(); i++)
	{
		ContentElement* o = elements[i];
		if (o)
			o->removeStoredMember();
	}
	elements.clear();
	return ContentElement::destruct();
}

void GroupElement::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	for (uint32_t i = 0; i < elements.size(); i++)
	{
		ContentElement* o = elements[i];
		if (o)
			o->prepareShutdown();
	}
	ContentElement::prepareShutdown();
}

bool GroupElement::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = ContentElement::countCylicMemberReferences(gcstate);
	for (uint32_t i = 0; i < elements.size(); i++)
	{
		ContentElement* o = elements[i];
		if (o)
			ret = o->countAllCylicMemberReferences(gcstate) || ret;
	}
	return ret;
}


ASFUNCTIONBODY_ATOM(GroupElement,_constructor)
{
	GroupElement* th=asAtomHandler::as<GroupElement>(obj);
	_NR<Vector> elements;
	_NR<EventDispatcher> eventMirror;
	ARG_CHECK(ARG_UNPACK(elements,NullRef)(th->elementFormat,NullRef)(eventMirror,NullRef)(th->textRotation,"rotate0"))
	if (elements)
	{
		for (uint32_t i = 0; i < elements->size(); i++)
		{
			ASObject* o = asAtomHandler::getObject(elements->at(i));
			if (o && o->is<ContentElement>())
			{
				o->incRef();
				o->addStoredMember();
				th->elements.push_back(o->as<ContentElement>());
			}
		}
	}
	if (eventMirror)
		LOG(LOG_NOT_IMPLEMENTED, "GroupElement constructor param 'eventMirror' not implemented");
}
ASFUNCTIONBODY_ATOM(GroupElement,getElementCount)
{
	GroupElement* th=asAtomHandler::as<GroupElement>(obj);
	ret = asAtomHandler::fromInt(th->elements.size());
}
ASFUNCTIONBODY_ATOM(GroupElement,getElementAt)
{
	GroupElement* th=asAtomHandler::as<GroupElement>(obj);
	int index;
	ARG_CHECK(ARG_UNPACK(index))
	if (index < 0 || (uint32_t)index >= th->elements.size())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	ContentElement* e = th->elements.at(index);
	if (e)
	{
		e->incRef();
		ret = asAtomHandler::fromObjectNoPrimitive(e);
	}
	else
		ret = asAtomHandler::nullAtom;
}
ASFUNCTIONBODY_ATOM(GroupElement,replaceElements)
{
	GroupElement* th=asAtomHandler::as<GroupElement>(obj);
	int beginIndex,endIndex;
	_NR<Vector> newElements;
	ARG_CHECK(ARG_UNPACK(beginIndex)(endIndex)(newElements,NullRef))
	if (newElements.isNull() && beginIndex==endIndex)
	{
		ret = asAtomHandler::nullAtom;
		return;
	}
	if (beginIndex < 0
		|| (uint32_t)beginIndex > th->elements.size()
		|| endIndex < 0
		|| (uint32_t)endIndex > th->elements.size())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	if (!newElements.isNull())
	{
		for (uint32_t i = 0; i < newElements->size(); i++)
		{
			if (asAtomHandler::isNull(newElements->at(i))
				|| newElements->at(i).uintval==obj.uintval
				|| !asAtomHandler::is<ContentElement>(newElements->at(i))
				|| asAtomHandler::is<TextBlock>(asAtomHandler::as<ContentElement>(newElements->at(i))->textBlock)
				)
			{
				createError<ArgumentError>(wrk,kInvalidArgumentError,"newElements");
				return;
			}
		}
	}
	ApplicationDomain* appdomain = wrk->rootClip->applicationDomain.getPtr();
	Template<Vector>::getInstanceS(wrk,ret,Class<ContentElement>::getClass(th->getSystemState()),appdomain);
	Vector* v = asAtomHandler::as<Vector>(ret);
	v->ensureLength(endIndex-beginIndex);
	uint32_t resindex=0;
	for (int32_t i = beginIndex; i < endIndex; i++)
	{
		ContentElement* o = th->elements[beginIndex];
		if (o)
		{
			o->groupElement.reset();
			o->incRef();
			v->set(resindex++,asAtomHandler::fromObject(o));
			o->removeStoredMember();
		}
		th->elements.erase(th->elements.begin()+beginIndex);
	}
	if (!newElements.isNull())
	{
		for (uint32_t i = 0; i < newElements->size(); i++)
		{
			th->elements.insert(th->elements.begin()+beginIndex+i,asAtomHandler::as<ContentElement>(newElements->at(i)));
			ASATOM_ADDSTOREDMEMBER(newElements->at(i));
		}
	}
}
ASFUNCTIONBODY_ATOM(GroupElement,splitTextElement)
{
	GroupElement* th=asAtomHandler::as<GroupElement>(obj);
	int elementIndex,splitIndex;
	ARG_CHECK(ARG_UNPACK(elementIndex)(splitIndex))
	if (elementIndex < 0 || (uint32_t)elementIndex >= th->elements.size())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	ContentElement* c = th->elements.at(elementIndex);
	if (!c->is<TextElement>())
	{
		createError<ArgumentError>(wrk,kInvalidParamError);
		return;
	}
	tiny_string s = asAtomHandler::toString(c->as<TextElement>()->text,wrk);
	if (splitIndex < 0 || (uint32_t)splitIndex >= s.numChars())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	TextElement* res = Class<TextElement>::getInstanceSNoArgs(wrk);
	res->text = asAtomHandler::fromString(wrk->getSystemState(),s.substr(splitIndex,UINT32_MAX));
	res->textBlock = c->textBlock;
	ASATOM_ADDSTOREDMEMBER(res->textBlock);
	ret = asAtomHandler::fromObjectNoPrimitive(res);

	c->as<TextElement>()->text = asAtomHandler::fromString(wrk->getSystemState(),s.substr(0,splitIndex));
	res->incRef();
	res->addStoredMember();
	th->elements.insert(th->elements.begin()+elementIndex+1,res);
}
bool GroupElement::fillTextLine(TextLine* textLine, bool fitSomething, _NR<TextLine> previousLine)
{
	for (auto it = elements.begin(); it != elements.end(); it++)
	{
		if (*it)
			(*it)->fillTextLine(textLine,fitSomething,previousLine);
	}
	textLine->updateSizes();
	return true;
}

bool GroupElement::isEmpty()
{
	bool ret=true;
	for (auto it = elements.begin(); it != elements.end(); it++)
	{
		if (*it && !(*it)->isEmpty())
		{
			ret = false;
			break;
		}
	}
	return ret;
}

TextLine::TextLine(ASWorker* wrk, Class_base* c, TextBlock* owner)
	:DisplayObjectContainer(wrk,c)
	,TextData()
	,TokenContainer(this)
	,textMetricsAscent(0)
	,textMetricsDescent(0)
	,textBlock(asAtomHandler::nullAtom),nextLine(asAtomHandler::nullAtom),previousLine(asAtomHandler::nullAtom),userData(asAtomHandler::nullAtom)
	,hasGraphicElement(false),hasTabs(false),rawTextLength(0),specifiedWidth(0),textBlockBeginIndex(0)
{
	subtype = SUBTYPE_TEXTLINE;
	if (owner)
	{
		owner->incRef();
		owner->addStoredMember();
		textBlock = asAtomHandler::fromObjectNoPrimitive(owner);
	}
}

void TextLine::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, DisplayObjectContainer, CLASS_FINAL | CLASS_SEALED);
	c->isReusable=true;
	c->setVariableAtomByQName("MAX_LINE_WIDTH",nsNameAndKind(),asAtomHandler::fromUInt((uint32_t)MAX_LINE_WIDTH),CONSTANT_TRAIT);

	c->setDeclaredMethodByQName("getAtomBidiLevel","",c->getSystemState()->getBuiltinFunction(getAtomBidiLevel,1,Class<Integer>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getAtomBounds","",c->getSystemState()->getBuiltinFunction(getAtomBounds,1,Class<Integer>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getAtomIndexAtCharIndex","",c->getSystemState()->getBuiltinFunction(getAtomIndexAtCharIndex,1,Class<Integer>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getBaselinePosition","",c->getSystemState()->getBuiltinFunction(getBaselinePosition,1,Class<Number>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("flushAtomData","",c->getSystemState()->getBuiltinFunction(flushAtomData),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("descent","",c->getSystemState()->getBuiltinFunction(getDescent,0,Class<Number>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("ascent","",c->getSystemState()->getBuiltinFunction(getAscent,0,Class<Number>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("textWidth","",c->getSystemState()->getBuiltinFunction(getTextWidth,0,Class<Number>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("textHeight","",c->getSystemState()->getBuiltinFunction(getTextHeight,0,Class<Number>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("unjustifiedTextWidth","",c->getSystemState()->getBuiltinFunction(getUnjustifiedTextWidth,0,Class<Number>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);

	// setting these is not allowed in textline
	c->setDeclaredMethodByQName("contextMenu","",c->getSystemState()->getBuiltinFunction(setterNotAllowed),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("contextMenu","",c->getSystemState()->getBuiltinFunction(getContextMenu),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("focusRect","",c->getSystemState()->getBuiltinFunction(setterNotAllowed),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("focusRect","",c->getSystemState()->getBuiltinFunction(getFocusRect),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("tabChildren","",c->getSystemState()->getBuiltinFunction(setterNotAllowed),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("tabChildren","",c->getSystemState()->getBuiltinFunction(getTabChildren),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("tabEnabled","",c->getSystemState()->getBuiltinFunction(setterNotAllowed),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("tabEnabled","",c->getSystemState()->getBuiltinFunction(getTabEnabled),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("tabIndex","",c->getSystemState()->getBuiltinFunction(setterNotAllowed),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("tabIndex","",c->getSystemState()->getBuiltinFunction(getTabIndex),GETTER_METHOD,true);

	REGISTER_GETTER_RESULTTYPE(c, textBlock,TextBlock);
	REGISTER_GETTER_RESULTTYPE(c, nextLine,TextLine);
	REGISTER_GETTER_RESULTTYPE(c, previousLine,TextLine);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, validity,ASString);
	REGISTER_GETTER_SETTER_RESULTTYPE(c, userData,ASObject);
	REGISTER_GETTER_RESULTTYPE(c, hasGraphicElement, Boolean);
	REGISTER_GETTER_RESULTTYPE(c, hasTabs, Boolean);
	REGISTER_GETTER_RESULTTYPE(c, rawTextLength, Integer);
	REGISTER_GETTER_RESULTTYPE(c, specifiedWidth, Number);
	REGISTER_GETTER_RESULTTYPE(c, textBlockBeginIndex, Integer);
}

void TextLine::finalize()
{
	ASATOM_REMOVESTOREDMEMBER(textBlock);
	textBlock=asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(nextLine);
	nextLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(previousLine);
	previousLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(userData);
	userData = asAtomHandler::nullAtom;
	DisplayObjectContainer::finalize();
}
bool TextLine::destruct()
{
	ASATOM_REMOVESTOREDMEMBER(textBlock);
	textBlock=asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(nextLine);
	nextLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(previousLine);
	previousLine = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(userData);
	userData = asAtomHandler::nullAtom;
	return DisplayObjectContainer::destruct();
}
void TextLine::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	ASObject* o;
	o = asAtomHandler::getObject(textBlock);
	if (o)
		o->prepareShutdown();
	o = asAtomHandler::getObject(nextLine);
	if (o)
		o->prepareShutdown();
	o = asAtomHandler::getObject(previousLine);
	if (o)
		o->prepareShutdown();
	o = asAtomHandler::getObject(userData);
	if (o)
		o->prepareShutdown();
	DisplayObjectContainer::prepareShutdown();
}
bool TextLine::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	if (skipCountCylicMemberReferences(gcstate))
		return gcstate.hasMember(this);
	bool ret = DisplayObjectContainer::countCylicMemberReferences(gcstate);
	ASObject* o;
	o = asAtomHandler::getObject(textBlock);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(nextLine);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(previousLine);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	o = asAtomHandler::getObject(userData);
	if (o)
		ret = o->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}

ASFUNCTIONBODY_GETTER(TextLine, textBlock)
ASFUNCTIONBODY_GETTER(TextLine, nextLine)
ASFUNCTIONBODY_GETTER(TextLine, previousLine)
ASFUNCTIONBODY_GETTER_SETTER(TextLine, validity)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextLine, userData,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER(TextLine, hasGraphicElement)
ASFUNCTIONBODY_GETTER(TextLine, hasTabs)
ASFUNCTIONBODY_GETTER(TextLine, rawTextLength)
ASFUNCTIONBODY_GETTER(TextLine, specifiedWidth)
ASFUNCTIONBODY_GETTER_NOT_IMPLEMENTED(TextLine, textBlockBeginIndex)

ASFUNCTIONBODY_ATOM(TextLine, getBaselinePosition)
{
	LOG(LOG_NOT_IMPLEMENTED,"TextLine.getBaselinePosition");
	asAtomHandler::setInt(ret,0);
}

ASFUNCTIONBODY_ATOM(TextLine, flushAtomData)
{
	// According to specs this method does nothing
}

ASFUNCTIONBODY_ATOM(TextLine, setterNotAllowed)
{
	createErrorWithMessage<ASError>(wrk,2181,"Error #2181: The TextLine class does not implement this property or method.");
}
ASFUNCTIONBODY_ATOM(TextLine, getContextMenu)
{
	ret = asAtomHandler::nullAtom;
}
ASFUNCTIONBODY_ATOM(TextLine, getFocusRect)
{
	ret = asAtomHandler::nullAtom;
}
ASFUNCTIONBODY_ATOM(TextLine, getTabChildren)
{
	ret = asAtomHandler::falseAtom;
}
ASFUNCTIONBODY_ATOM(TextLine, getTabEnabled)
{
	ret = asAtomHandler::falseAtom;
}
ASFUNCTIONBODY_ATOM(TextLine, getTabIndex)
{
	ret = asAtomHandler::fromInt(-1);
}

ASFUNCTIONBODY_ATOM(TextLine, getAtomBidiLevel)
{
	// TextLine* th=asAtomHandler::as<TextLine>(obj);
	LOG(LOG_NOT_IMPLEMENTED,"TextLine.getAtomBidiLevel always returns 0");
	asAtomHandler::setInt(ret,0);
}

ASFUNCTIONBODY_ATOM(TextLine, getAtomBounds)
{
	TextLine* th=asAtomHandler::as<TextLine>(obj);
	int atomIndex;
	ARG_CHECK(ARG_UNPACK(atomIndex));
	if (atomIndex<0 || (uint32_t)atomIndex>th->getText().numChars())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	int x=0,y=0,w=0,h=0;
	uint32_t charpos=0;
	for (auto it = th->textlines.begin(); it != th->textlines.end(); it++)
	{
		if (charpos+(*it).text.numChars() < (uint32_t)atomIndex)
		{
			x+=(*it).textwidth;
			y+=(*it).height;
			charpos+=(*it).text.numChars();
		}
		else
		{
			tiny_string s = (*it).text.substr(0,atomIndex-charpos);
			number_t textwidth,textheight;
			th->getTextSizes(wrk->getSystemState(),(*it).format,th->embeddedFont,s,textwidth,textheight);
			x+=textwidth;
			s = (*it).text.substr(atomIndex-charpos,1);
			th->getTextSizes(wrk->getSystemState(),(*it).format,th->embeddedFont,s,textwidth,textheight);
			w=textwidth;
			h=textheight;
			break;
		}
	}
	Rectangle* rc = Class<Rectangle>::getInstanceSNoArgs(wrk);
	rc->x=x/TWIPS_FACTOR;
	rc->y=y/TWIPS_FACTOR;
	rc->width=w/TWIPS_FACTOR;
	rc->height=h/TWIPS_FACTOR;
	LOG(LOG_NOT_IMPLEMENTED,"TextLine.getAtomBounds rectangle is based on charIndex, not atomIndex:"<<atomIndex<<" "<<rc->getRect());
	ret = asAtomHandler::fromObjectNoPrimitive(rc);
}

ASFUNCTIONBODY_ATOM(TextLine, getAtomIndexAtCharIndex)
{
	//TextLine* th=asAtomHandler::as<TextLine>(obj);
	int charIndex;
	ARG_CHECK(ARG_UNPACK(charIndex));
	LOG(LOG_NOT_IMPLEMENTED,"TextLine.getAtomIndexAtCharIndex always returns the charIndex:"<<charIndex);
	asAtomHandler::setInt(ret,charIndex);
}

ASFUNCTIONBODY_ATOM(TextLine, getDescent)
{
	TextLine* th=asAtomHandler::as<TextLine>(obj);
	asAtomHandler::setInt(ret,th->textMetricsDescent/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextLine, getAscent)
{
	TextLine* th=asAtomHandler::as<TextLine>(obj);
	asAtomHandler::setInt(ret,th->textMetricsAscent/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextLine, getTextWidth)
{
	TextLine* th=asAtomHandler::as<TextLine>(obj);
	asAtomHandler::setInt(ret,th->textWidth/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextLine, getTextHeight)
{
	TextLine* th=asAtomHandler::as<TextLine>(obj);
	asAtomHandler::setInt(ret,th->textHeight/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextLine, getUnjustifiedTextWidth)
{
	TextLine* th=asAtomHandler::as<TextLine>(obj);
	asAtomHandler::setInt(ret,th->width/TWIPS_FACTOR);
}

void TextLine::updateSizes()
{
	number_t w,h;
	w = width;
	h = height;
	FormatText format;
	if (!this->textlines.empty())
		format = this->textlines.front().format;
	//Compute (text)width, (text)height
	getTextSizes(getSystemState(),format,nullptr,this->getText(), w, h);
	textWidth = w;
	textHeight = h;
	if (embeddedFont)
	{
		textMetricsAscent = embeddedFont->getAscent()*format.fontSize;
		textMetricsDescent = embeddedFont->getDescent()*format.fontSize;
	}
	else
	{
		float a=0,d=0;
		nanoVGgetTextMetrics(getSystemState(), this->nanoVGFontID, format.fontSize,a,d);
		textMetricsAscent = a;
		textMetricsDescent = d;
	}
	width=textWidth;
	height=textHeight;
}

string TextLine::toDebugString() const
{
	string res = DisplayObjectContainer::toDebugString();
	res += " (";
	res += this->validity;
	res += ")";
	if (asAtomHandler::isObject(textBlock))
	{
		char buf[100];
		sprintf(buf," ow:%p",asAtomHandler::getObject(textBlock));
		res += buf;
	}
	res += " \"";
	res += this->getText();
	res += "\"";
	return res;
}

bool TextLine::boundsRect(number_t& xmin, number_t& xmax, number_t& ymin, number_t& ymax, bool visibleOnly)
{
	if (visibleOnly && !this->isVisible())
		return false;
	xmin=0;
	xmax=width;
	ymin=0;
	ymax=height;
	return true;
}

void TextLine::requestInvalidation(InvalidateQueue* q, bool forceTextureRefresh)
{
	DisplayObjectContainer::requestInvalidation(q,forceTextureRefresh);
	if (!tokensEmpty())
		TokenContainer::requestInvalidation(q,forceTextureRefresh);
	else
	{
		requestInvalidationFilterParent(q);
		q->addToInvalidateQueue(this);
	}
}

IDrawable* TextLine::invalidate(bool smoothing)
{
	number_t x,y;
	number_t width,height;
	number_t bxmin,bxmax,bymin,bymax;
	if(boundsRect(bxmin,bxmax,bymin,bymax,false)==false)
	{
		//No contents, nothing to do
		return nullptr;
	}
	ColorTransformBase ct;
	ct.fillConcatenated(this);
	MATRIX matrix = getMatrix();
	bool isMask=this->isMask();
	MATRIX m;
	m.scale(matrix.getScaleX(),matrix.getScaleY());
	computeBoundsForTransformedRect(bxmin,bxmax,bymin,bymax,x,y,width,height,m);
	tokens.clear();
	if (embeddedFont)
	{
		scaling = 1.0f/1024.0f/20.0f;
		int32_t startposy = TEXTFIELD_PADDING;
		RGBA color(textColor.Red,textColor.Green,textColor.Blue,0xff);
		for (auto it = textlines.begin(); it != textlines.end(); it++)
		{
			if (isPassword)
			{
				tiny_string pwtxt;
				for (uint32_t i = 0; i < (*it).text.numChars(); i++)
					pwtxt+="*";
				embeddedFont->fillTextTokens(tokens,pwtxt,(*it).format,color,leading,TEXTFIELD_PADDING+(*it).autosizeposition,startposy);
			}
			else
				embeddedFont->fillTextTokens(tokens,(*it).text,(*it).format,color,leading,TEXTFIELD_PADDING+(*it).autosizeposition,startposy);
			startposy += this->leading+(embeddedFont->getAscent()+embeddedFont->getDescent()+embeddedFont->getLeading())*fontSize/1024;
		}
		if (tokens.empty())
		{
			this->resetNeedsTextureRecalculation();
			return new RefreshableDrawable(x, y, ceil(width), ceil(height)
										   , matrix.getScaleX(), matrix.getScaleY()
										   , isMask, cacheAsBitmap
										   , getScaleFactor(), getConcatenatedAlpha()
										   , ct, smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode(),matrix);
		}
		return TokenContainer::invalidate(smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,false,tokens);
	}
	if (getLineCount()==0)
		return nullptr;
	if(width==0 || height==0)
		return nullptr;
	float xscale = getConcatenatedMatrix().getScaleX();
	float yscale = getConcatenatedMatrix().getScaleY();
	// use specialized Renderer from EngineData, if available, otherwise fallback to nanoVG text rendering
	IDrawable* res = this->getSystemState()->getEngineData()->getTextRenderDrawable(*this,matrix, x, y, ceil(width), ceil(height),
																					xscale,yscale,isMask,cacheAsBitmap, 1.0f,getConcatenatedAlpha(),
																					ColorTransformBase(),
																					smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode());
	if (res != nullptr)
		return res;
	this->resetNeedsTextureRecalculation();
	res = new RefreshableDrawable(matrix.getTranslateX(),matrix.getTranslateY(), ceil(width), ceil(height)
								  , matrix.getScaleX(), matrix.getScaleY()
								  , isMask, cacheAsBitmap
								  , 1.0, getConcatenatedAlpha()
								  , ct, smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode(),matrix);
	res->getState()->textdata = *this;
	res->getState()->renderWithNanoVG = true;
	return res;
}

_NR<DisplayObject> TextLine::hitTestImpl(const Vector2f& globalPoint, const Vector2f& localPoint, HIT_TYPE type,bool interactiveObjectsOnly)
{
	number_t xmin,xmax,ymin,ymax;
	// TODO: Add an overload for RECT.
	boundsRect(xmin,xmax,ymin,ymax,false);
	//TODO: Add a point intersect function to RECT, and use that instead.
	if( xmin <= localPoint.x && localPoint.x <= xmax && ymin <= localPoint.y && localPoint.y <= ymax)
	{
		incRef();
		return _MNR(this);
	}
	else
	{
		return DisplayObjectContainer::hitTestImpl(globalPoint, localPoint, type, interactiveObjectsOnly);
	}
}

void TabStop::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_FINAL | CLASS_SEALED);
}

ASFUNCTIONBODY_ATOM(TabStop,_constructor)
{
	LOG(LOG_NOT_IMPLEMENTED, "TabStop constructor not implemented");
}
void BreakOpportunity::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("ALL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"all"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ANY",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"any"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("AUTO",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"auto"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NONE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"none"),CONSTANT_TRAIT);
}
void CFFHinting::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("HORIZONTAL_STEM",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"horizontalStem"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NONE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"none"),CONSTANT_TRAIT);
}
void DigitCase::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("DEFAULT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"default"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("LINING",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"lining"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("OLD_STYLE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"oldStyle"),CONSTANT_TRAIT);
}
void DigitWidth::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("DEFAULT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"default"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("PROPORTIONAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"proportional"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("TABULAR",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"tabular"),CONSTANT_TRAIT);
}
void JustificationStyle::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("PRIORITIZE_LEAST_ADJUSTMENT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"prioritizeLeastAdjustment"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("PUSH_IN_KINSOKU",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"pushInKinsoku"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("PUSH_OUT_ONLY",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"pushOutOnly"),CONSTANT_TRAIT);
}
void LigatureLevel::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("COMMON",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"common"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("EXOTIC",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"exotic"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("MINIMUM",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"minimum"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NONE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"none"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("UNCOMMON",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"uncommon"),CONSTANT_TRAIT);
}
void RenderingMode::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("CFF",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"cff"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NORMAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"normal"),CONSTANT_TRAIT);
}
void TabAlignment::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("CENTER",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"center"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("DECIMAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"decimal"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("END",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"end"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("START",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"start"),CONSTANT_TRAIT);
}
void TextLineValidity::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("INVALID",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"invalid"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("POSSIBLY_INVALID",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"possiblyInvalid"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("STATIC",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"static"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("VALID",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"valid"),CONSTANT_TRAIT);
}
void TextRotation::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("AUTO",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"auto"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ROTATE_0",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"rotate0"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ROTATE_180",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"rotate180"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ROTATE_270",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"rotate270"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ROTATE_90",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"rotate90"),CONSTANT_TRAIT);
}
