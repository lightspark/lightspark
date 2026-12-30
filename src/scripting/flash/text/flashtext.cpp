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

#include "platforms/engineutils.h"
#include "scripting/flash/text/flashtext.h"
#include "scripting/flash/geom/Rectangle.h"
#include "scripting/flash/display/RootMovieClip.h"
#include "scripting/flash/display/Stage.h"
#include "scripting/flash/system/ApplicationDomain.h"
#include "scripting/flash/ui/keycodes.h"
#include "scripting/class.h"
#include "compat.h"
#include "backends/geometry.h"
#include "backends/rendering_context.h"
#include "backends/cachedsurface.h"
#include "scripting/argconv.h"
#include <3rdparty/pugixml/src/pugixml.hpp>
#include "parsing/tags.h"
#include "scripting/toplevel/Array.h"
#include "scripting/toplevel/Integer.h"
#include "scripting/toplevel/toplevel.h"
#include "scripting/toplevel/Global.h"

using namespace std;
using namespace lightspark;

#define BULLER_INDENT 36.0
void AntiAliasType::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("ADVANCED",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"advanced"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NORMAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"normal"),CONSTANT_TRAIT);
}

void ASFont::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_SEALED);
	c->setDeclaredMethodByQName("enumerateFonts","",c->getSystemState()->getBuiltinFunction(enumerateFonts,0,Class<Array>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,false);
	c->setDeclaredMethodByQName("registerFont","",c->getSystemState()->getBuiltinFunction(registerFont),NORMAL_METHOD,false);
	c->setDeclaredMethodByQName("hasGlyphs","",c->getSystemState()->getBuiltinFunction(hasGlyphs,1,Class<Boolean>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);

	REGISTER_GETTER_RESULTTYPE(c,fontName,ASString);
	REGISTER_GETTER_RESULTTYPE(c,fontStyle,ASString);
	REGISTER_GETTER_RESULTTYPE(c,fontType,ASString);
}
void ASFont::SetFont(tiny_string& fontname,bool is_bold,bool is_italic, bool is_Embedded, bool is_EmbeddedCFF)
{
	fontName = fontname;
	fontStyle = (is_bold ? 
					 (is_italic ? "boldItalic" : "bold") :
					 (is_italic ? "italic" : "regular")
					 );
	fontType = (is_Embedded ?
					(is_EmbeddedCFF ? "embeddedCFF" : "embedded") :
					"device");
}

ASFUNCTIONBODY_GETTER(ASFont, fontName)
ASFUNCTIONBODY_GETTER(ASFont, fontStyle)
ASFUNCTIONBODY_GETTER(ASFont, fontType)

ASFUNCTIONBODY_ATOM(ASFont,enumerateFonts)
{
	bool enumerateDeviceFonts=false;
	ARG_CHECK(ARG_UNPACK(enumerateDeviceFonts,false));

	if (enumerateDeviceFonts)
		LOG(LOG_NOT_IMPLEMENTED,"Font::enumerateFonts: flag enumerateDeviceFonts is not handled");
	Array* res = Class<Array>::getInstanceSNoArgs(wrk);
	wrk->getSystemState()->forEachEmbeddedFont([&](ASFont* font)
	{
		font->incRef();
		res->push(asAtomHandler::fromObject(font));
	});
	ret = asAtomHandler::fromObject(res);
}
ASFUNCTIONBODY_ATOM(ASFont,registerFont)
{
	_NR<ASObject> fontclass;
	ARG_CHECK(ARG_UNPACK(fontclass));
	if (!fontclass->is<Class_inherit>())
	{
		createError<ArgumentError>(wrk,kCheckTypeFailedError,
								  fontclass->getClassName(),
								  Class<ASFont>::getClass(wrk->getSystemState())->getQualifiedClassName());
		return;
	}
	ASFont* font = new (fontclass->as<Class_base>()->memoryAccount) ASFont(wrk,fontclass->as<Class_base>());
	fontclass->as<Class_inherit>()->checkScriptInit();
	fontclass->as<Class_base>()->setupDeclaredTraits(font);
	font->constructionComplete();
	font->setConstructIndicator();
	wrk->getSystemState()->registerGlobalFont(font);
}
ASFUNCTIONBODY_ATOM(ASFont,hasGlyphs)
{
	ASFont* th = asAtomHandler::as<ASFont>(obj);
	tiny_string text;
	ARG_CHECK(ARG_UNPACK(text));
	if (th->fontType == "embedded")
	{
		FontTag* f = wrk->getSystemState()->mainClip->applicationDomain->getEmbeddedFont(th->fontName);
		if (f)
		{
			asAtomHandler::setBool(ret,f->hasGlyphs(text));
			return;
		}
	}
	LOG(LOG_NOT_IMPLEMENTED,"Font.hasGlyphs always returns true for not embedded fonts:"<<text<<" "<<th->fontName<<" "<<th->fontStyle<<" "<<th->fontType);
	asAtomHandler::setBool(ret,true);
}
TextField::TextField(ASWorker* wrk, Class_base* c, const TextData& textData, bool _selectable, bool readOnly, const char *varname, DefineEditTextTag *_tag)
	:InteractiveObject(wrk,c)
	,TextData(textData)
	,TokenContainer(this)
	,type(ET_READ_ONLY)
	,antiAliasType(AA_ADVANCED)
	,gridFitType(GF_PIXEL)
	,textInteractionMode(TI_NORMAL)
	,restrictChars(asAtomHandler::nullAtom)
	,autosizeposition(0)
	,tagvarname(varname,true)
	,tagvartarget(nullptr)
	,tag(_tag)
	,originalXPosition(0)
	,originalWidth(textData.width)
	,fillstyleBackgroundColor(0xff)
	,lineStyleBorder(0xff)
	,lineStyleCaret(0xff)
	,linemutex(new Mutex())
	,inAVM1syncVar(false)
	,inUpdateVarBinding(false)
	,isHtml(false)
	,alwaysShowSelection(false)
	,caretIndex(-1)
	,condenseWhite(false)
	,maxChars(_tag ? int32_t(_tag->MaxLength) : 0)
	,mouseWheelEnabled(true)
	,selectable(_selectable)
	,selectionBeginIndex(-1)
	,selectionEndIndex(-1)
	,sharpness(0)
	,thickness(0)
	,useRichTextClipboard(false)
{
	subtype=SUBTYPE_TEXTFIELD;
	this->swfversion = this->loadedFrom->version;
	if (!readOnly)
	{
		type = ET_EDITABLE;
		tabEnabled = asAtomHandler::trueAtom;
	}
	fillstyleTextColor.push_back(0xff);
	setupTag(tag);
}

void TextField::setupTag(DictionaryTag* tag)
{
	DefineEditTextTag* t = (DefineEditTextTag*)tag;
	this->tag = t;
	if (t)
	{
		this->antiAliasType = t->UseFlashType ? AA_ADVANCED : AA_NORMAL;
		this->sharpness = t->Sharpness;
		this->thickness = t->Thickness;
		this->align = ALIGNMENT(t->Align+1);
	}
}

TextField::~TextField()
{
	delete linemutex;
	linemutex=nullptr;
}

void TextField::sinit(Class_base* c)
{
	CLASS_SETUP(c, InteractiveObject, _constructor, CLASS_SEALED);

	// methods
	c->setDeclaredMethodByQName("appendText","",c->getSystemState()->getBuiltinFunction(TextField:: appendText),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getTextFormat","",c->getSystemState()->getBuiltinFunction(_getTextFormat),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("setTextFormat","",c->getSystemState()->getBuiltinFunction(_setTextFormat),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getCharIndexAtPoint","",c->getSystemState()->getBuiltinFunction(_getCharIndexAtPoint),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getLineIndexAtPoint","",c->getSystemState()->getBuiltinFunction(_getLineIndexAtPoint),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getLineIndexOfChar","",c->getSystemState()->getBuiltinFunction(_getLineIndexOfChar),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getLineLength","",c->getSystemState()->getBuiltinFunction(_getLineLength),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getLineMetrics","",c->getSystemState()->getBuiltinFunction(_getLineMetrics),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getLineOffset","",c->getSystemState()->getBuiltinFunction(_getLineOffset),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getLineText","",c->getSystemState()->getBuiltinFunction(_getLineText),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("replaceSelectedText","",c->getSystemState()->getBuiltinFunction(_replaceSelectedText),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("replaceText","",c->getSystemState()->getBuiltinFunction(_replaceText),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("setSelection","",c->getSystemState()->getBuiltinFunction(_setSelection),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getCharBoundaries","",c->getSystemState()->getBuiltinFunction(_getCharBoundaries),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getFirstCharInParagraph","",c->getSystemState()->getBuiltinFunction(getFirstCharInParagraph,1,Class<Integer>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getParagraphLength","",c->getSystemState()->getBuiltinFunction(getParagraphLength,1,Class<Integer>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);

	// properties
	c->setDeclaredMethodByQName("antiAliasType","",c->getSystemState()->getBuiltinFunction(TextField::_getAntiAliasType),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("antiAliasType","",c->getSystemState()->getBuiltinFunction(TextField::_setAntiAliasType),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("autoSize","",c->getSystemState()->getBuiltinFunction(TextField::_setAutoSize),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("autoSize","",c->getSystemState()->getBuiltinFunction(TextField::_getAutoSize),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("defaultTextFormat","",c->getSystemState()->getBuiltinFunction(TextField::_getDefaultTextFormat),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("defaultTextFormat","",c->getSystemState()->getBuiltinFunction(TextField::_setDefaultTextFormat),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("gridFitType","",c->getSystemState()->getBuiltinFunction(TextField::_getGridFitType),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("gridFitType","",c->getSystemState()->getBuiltinFunction(TextField::_setGridFitType),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("height","",c->getSystemState()->getBuiltinFunction(TextField::_getHeight),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("height","",c->getSystemState()->getBuiltinFunction(TextField::_setHeight),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("htmlText","",c->getSystemState()->getBuiltinFunction(TextField::_getHtmlText,0,Class<ASString>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("htmlText","",c->getSystemState()->getBuiltinFunction(TextField::_setHtmlText),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("length","",c->getSystemState()->getBuiltinFunction(TextField::_getLength,0,Class<Integer>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("text","",c->getSystemState()->getBuiltinFunction(TextField::_getText,0,Class<ASString>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("text","",c->getSystemState()->getBuiltinFunction(TextField::_setText),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("textHeight","",c->getSystemState()->getBuiltinFunction(TextField::_getTextHeight),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("textWidth","",c->getSystemState()->getBuiltinFunction(TextField::_getTextWidth),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("width","",c->getSystemState()->getBuiltinFunction(TextField::_getWidth),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("width","",c->getSystemState()->getBuiltinFunction(TextField::_setWidth),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("wordWrap","",c->getSystemState()->getBuiltinFunction(TextField::_setWordWrap),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("wordWrap","",c->getSystemState()->getBuiltinFunction(TextField::_getWordWrap),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("numLines","",c->getSystemState()->getBuiltinFunction(TextField::_getNumLines,0,Class<Integer>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("maxScrollH","",c->getSystemState()->getBuiltinFunction(TextField::_getMaxScrollH,0,Class<Integer>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("maxScrollV","",c->getSystemState()->getBuiltinFunction(TextField::_getMaxScrollV,0,Class<Integer>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("bottomScrollV","",c->getSystemState()->getBuiltinFunction(TextField::_getBottomScrollV,0,Class<Integer>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("restrict","",c->getSystemState()->getBuiltinFunction(TextField::_getRestrict),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("restrict","",c->getSystemState()->getBuiltinFunction(TextField::_setRestrict),SETTER_METHOD,true);
	c->setDeclaredMethodByQName("textInteractionMode","",c->getSystemState()->getBuiltinFunction(TextField::_getTextInteractionMode),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("displayAsPassword","",c->getSystemState()->getBuiltinFunction(TextField::_getdisplayAsPassword),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("displayAsPassword","",c->getSystemState()->getBuiltinFunction(TextField::_setdisplayAsPassword),SETTER_METHOD,true);
	// undocumented property, see ruffle test avm2/edittext_mouse_selection
	c->setDeclaredMethodByQName("selectedText","",c->getSystemState()->getBuiltinFunction(TextField::_getSelectedText,0,Class<ASString>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,true);

	// special handling neccessary when getting/setting x
	c->setDeclaredMethodByQName("x","",c->getSystemState()->getBuiltinFunction(TextField::_getTextFieldX),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("x","",c->getSystemState()->getBuiltinFunction(TextField::_setTextFieldX),SETTER_METHOD,true);

	c->setDeclaredMethodByQName("embedFonts","",c->getSystemState()->getBuiltinFunction(TextField::_getEmbedFonts),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("embedFonts","",c->getSystemState()->getBuiltinFunction(TextField::_setEmbedFonts),SETTER_METHOD,true);

	REGISTER_GETTER_SETTER(c, alwaysShowSelection);
	REGISTER_GETTER_SETTER(c, background);
	REGISTER_GETTER_SETTER(c, backgroundColor);
	REGISTER_GETTER_SETTER(c, border);
	REGISTER_GETTER_SETTER(c, borderColor);
	REGISTER_GETTER(c, caretIndex);
	REGISTER_GETTER_SETTER(c, condenseWhite);
	REGISTER_GETTER_SETTER(c, maxChars);
	REGISTER_GETTER_SETTER(c, multiline);
	REGISTER_GETTER_SETTER(c, mouseWheelEnabled);
	REGISTER_GETTER_SETTER(c, scrollH);
	REGISTER_GETTER_SETTER(c, scrollV);
	REGISTER_GETTER_SETTER(c, selectable);
	REGISTER_GETTER(c, selectionBeginIndex);
	REGISTER_GETTER(c, selectionEndIndex);
	REGISTER_GETTER_SETTER(c, sharpness);
	REGISTER_GETTER_SETTER(c, styleSheet);
	REGISTER_GETTER_SETTER(c, textColor);
	REGISTER_GETTER_SETTER(c, thickness);
	REGISTER_GETTER_SETTER(c, type);
	REGISTER_GETTER_SETTER(c, useRichTextClipboard);
}

ASFUNCTIONBODY_GETTER_SETTER(TextField, alwaysShowSelection) // stub
ASFUNCTIONBODY_GETTER_SETTER(TextField, background)
ASFUNCTIONBODY_GETTER_SETTER(TextField, backgroundColor)
ASFUNCTIONBODY_GETTER_SETTER(TextField, border)
ASFUNCTIONBODY_GETTER_SETTER(TextField, borderColor)
ASFUNCTIONBODY_GETTER(TextField, caretIndex)
ASFUNCTIONBODY_GETTER_SETTER(TextField, condenseWhite)
ASFUNCTIONBODY_GETTER_SETTER(TextField, maxChars) // stub
ASFUNCTIONBODY_GETTER_SETTER(TextField, multiline)
ASFUNCTIONBODY_GETTER_SETTER(TextField, mouseWheelEnabled) // stub
ASFUNCTIONBODY_GETTER_SETTER_CB(TextField, scrollH, validateScrollH)
ASFUNCTIONBODY_GETTER_SETTER_CB(TextField, scrollV, validateScrollV)
ASFUNCTIONBODY_GETTER_SETTER(TextField, selectable)
ASFUNCTIONBODY_GETTER(TextField, selectionBeginIndex)
ASFUNCTIONBODY_GETTER(TextField, selectionEndIndex)
ASFUNCTIONBODY_GETTER_SETTER_CB(TextField, sharpness, validateSharpness) // stub
ASFUNCTIONBODY_GETTER_SETTER(TextField, styleSheet) // stub
ASFUNCTIONBODY_GETTER_SETTER(TextField, textColor)
ASFUNCTIONBODY_GETTER_SETTER_CB(TextField, thickness, validateThickness) // stub
ASFUNCTIONBODY_GETTER_SETTER(TextField, useRichTextClipboard) // stub

void TextField::finalize()
{
	InteractiveObject::finalize();
	if (tagvartarget)
		tagvartarget->removeStoredMember();
	tagvartarget=nullptr;
	ASATOM_REMOVESTOREDMEMBER(restrictChars);
	restrictChars=asAtomHandler::nullAtom;
	styleSheet.reset();
	getSystemState()->removeJob(this);
}

void TextField::prepareShutdown()
{
	if (preparedforshutdown)
		return;
	InteractiveObject::prepareShutdown();
	ASObject* restrict = asAtomHandler::getObject(restrictChars);
	if(restrict)
		restrict->prepareShutdown();
	if (styleSheet)
		styleSheet->prepareShutdown();
	if (tagvartarget)
		tagvartarget->prepareShutdown();
	tag=nullptr;
}
bool TextField::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	if (skipCountCylicMemberReferences(gcstate))
		return gcstate.hasMember(this);
	bool ret = InteractiveObject::countCylicMemberReferences(gcstate);
	ASObject* restrict = asAtomHandler::getObject(restrictChars);
	if(restrict)
		ret = restrict->countAllCylicMemberReferences(gcstate) || ret;
	if (tagvartarget)
		ret = tagvartarget->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}

bool TextField::boundsRect(number_t& xmin, number_t& xmax, number_t& ymin, number_t& ymax, bool visibleOnly)
{
	if (visibleOnly && !this->isVisible())
		return false;
	if (this->type == ET_EDITABLE && tag)
	{
		xmin=tag->Bounds.Xmin;
		xmax=tag->Bounds.Xmax;
		ymin=tag->Bounds.Ymin;
		ymax=tag->Bounds.Ymax;
		return true;
	}
	if ((!this->legacy || (tag==nullptr) || autoSize!=AS_NONE))
	{
		xmin=tag ? tag->Bounds.Xmin : 0.0f;
		if (wordWrap || autoSize==AS_NONE)
			xmax=max(0.0f,float(width))+ (tag ? tag->Bounds.Xmin : 0.0f);
		else
			xmax=max(0.0f,float(textWidth+autosizeposition))+2*TEXTFIELD_PADDING+ (tag ? tag->Bounds.Xmin : 0.0f);
		ymin=tag ? tag->Bounds.Ymin : 0.0f;
		ymax=max(0.0f,float(height)+(tag ? tag->Bounds.Ymin :0.0f));
		return true;
	}
	xmin=tag->Bounds.Xmin;
	if (wordWrap)
		xmax=max(0.0f,float(width)+tag->Bounds.Xmin);
	else
		xmax=max(0.0f,float(textWidth)+2*TEXTFIELD_PADDING+tag->Bounds.Xmin);
	ymin=tag->Bounds.Ymin;
	ymax=max(0.0f,float(height)+tag->Bounds.Ymin);
	return true;
}

_NR<DisplayObject> TextField::hitTestImpl(const Vector2f&, const Vector2f& localPoint, HIT_TYPE type,bool interactiveObjectsOnly)
{
	/* I suppose one does not have to actually hit a character */
	number_t xmin,xmax,ymin,ymax;
	// TODO: Add an overload for RECT.
	boundsRect(xmin,xmax,ymin,ymax,false);
	//TODO: Add a point intersect function to RECT, and use that instead.
	if( xmin <= localPoint.x && localPoint.x <= xmax && ymin <= localPoint.y && localPoint.y <= ymax)
	{
		if (interactiveObjectsOnly && this->tag && this->tag->WasStatic && this->type == ET_READ_ONLY && (type == MOUSE_CLICK_HIT || type == DOUBLE_CLICK_HIT))
		{
			// it seems that TextFields are not set as target to MouseEvents if constructed from a DefineEditTextTag that has the flag WasStatic 
			if (this->getParent())
			{
				this->getParent()->incRef();
				return _MNR(this->getParent());
			}
			return NullRef;
		}
		incRef();
		return _MNR(this);
	}
	else
		return NullRef;
}

ASFUNCTIONBODY_ATOM(TextField,_constructor)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	InteractiveObject::_constructor(ret,wrk,obj,nullptr,0);
	th->restrictChars=asAtomHandler::nullAtom;
}

ASFUNCTIONBODY_ATOM(TextField,_getdisplayAsPassword)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	asAtomHandler::setBool(ret,th->isPassword);
}

ASFUNCTIONBODY_ATOM(TextField,_setdisplayAsPassword)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	bool displayAsPassword;
	ARG_CHECK(ARG_UNPACK(displayAsPassword));
	th->isPassword=displayAsPassword;
	th->setSizeAndPositionFromAutoSize();
	th->hasChanged=true;
	th->setNeedsTextureRecalculation();
	if(th->onStage && th->isVisible())
		th->requestInvalidation(th->getSystemState());
}

ASFUNCTIONBODY_ATOM(TextField,_getWordWrap)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	asAtomHandler::setBool(ret,th->wordWrap);
}

ASFUNCTIONBODY_ATOM(TextField,_setWordWrap)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	bool WordWrap;
	ARG_CHECK(ARG_UNPACK(WordWrap));
	th->wordWrap = WordWrap;
	th->setSizeAndPositionFromAutoSize();
	th->hasChanged=true;
	th->setNeedsTextureRecalculation();
	if(th->onStage && th->isVisible())
		th->requestInvalidation(th->getSystemState());
}

ASFUNCTIONBODY_ATOM(TextField,_getAutoSize)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	switch(th->autoSize)
	{
		case AS_NONE:
		case AS_JUSTIFY:
			ret = asAtomHandler::fromString(wrk->getSystemState(),"none");
			return;
		case AS_LEFT:
			ret = asAtomHandler::fromString(wrk->getSystemState(),"left");
			return;
		case AS_RIGHT:
			ret =asAtomHandler::fromString(wrk->getSystemState(),"right");
			return;
		case AS_CENTER:
			ret = asAtomHandler::fromString(wrk->getSystemState(),"center");
			return;
	}
}

ASFUNCTIONBODY_ATOM(TextField,_setAutoSize)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	tiny_string autoSizeString;
	ARG_CHECK(ARG_UNPACK(autoSizeString));

	ALIGNMENT newAutoSize = AS_NONE;
	if(autoSizeString == "none" || (!th->loadedFrom->usesActionScript3 && autoSizeString=="false"))
		newAutoSize = AS_NONE;
	else if (autoSizeString == "left" || (!th->loadedFrom->usesActionScript3 && autoSizeString=="true"))
		newAutoSize = AS_LEFT;
	else if (autoSizeString == "right")
		newAutoSize = AS_RIGHT;
	else if (autoSizeString == "center")
		newAutoSize = AS_CENTER;
	else
	{
		createError<ArgumentError>(wrk,kInvalidEnumError, "autoSize");
		return;
	}

	if (th->autoSize != newAutoSize)
	{
		th->autoSize = newAutoSize;
		th->setSizeAndPositionFromAutoSize();
		th->hasChanged=true;
		th->setNeedsTextureRecalculation();
		if(th->onStage && th->isVisible())
			th->requestInvalidation(th->getSystemState());
	}
}
void TextField::setSizeAndPositionFromAutoSize(bool updatewidth)
{
	if (autoSize == AS_NONE)
	{
		switch (align)
		{
			case AS_RIGHT:
				linemutex->lock();
				autosizeposition = width-textWidth-TEXTFIELD_PADDING*2;
				for (auto it = textlines.begin(); it != textlines.end(); it++)
				{
					if ((*it).textwidth < textWidth)
						(*it).autosizeposition = (textWidth+TEXTFIELD_PADDING*2-(*it).textwidth);
					else
						(*it).autosizeposition = 0;
				}
				linemutex->unlock();
				break;
			case AS_CENTER:
				linemutex->lock();
				autosizeposition = (width-textWidth-TEXTFIELD_PADDING*2)/2;
				for (auto it = textlines.begin(); it != textlines.end(); it++)
				{
					if ((*it).textwidth < textWidth)
						(*it).autosizeposition = (textWidth+TEXTFIELD_PADDING*2-(*it).textwidth)/2;
					else
						(*it).autosizeposition = 0;
				}
				linemutex->unlock();
				break;
			default:
				autosizeposition = 0;
				break;
		}
		if (updatewidth && !wordWrap)
			width = originalWidth;
		return;
	}
	switch (autoSize)
	{
		case AS_RIGHT:
			linemutex->lock();
			autosizeposition = 0;
			if (!wordWrap) // not in the specs but Adobe changes x position if wordWrap is not set
			{
				this->setX((originalXPosition + (int(originalWidth-TEXTFIELD_PADDING*2 - textWidth))*sx)/TWIPS_FACTOR);
				if (updatewidth)
					width = textWidth+TEXTFIELD_PADDING*2;
			}
			else
				autosizeposition = max(0.0f,float(width-TEXTFIELD_PADDING*2)-textWidth);
			for (auto it = textlines.begin(); it != textlines.end(); it++)
			{
				if ((*it).textwidth< textWidth)
					(*it).autosizeposition = (textWidth-(*it).textwidth);
				else
					(*it).autosizeposition = 0;
			}
			linemutex->unlock();
			break;
		case AS_CENTER:
			autosizeposition = 0;
			if (!wordWrap) // not in the specs but Adobe changes x position if wordWrap is not set
			{
				this->setX((originalXPosition + (int(originalWidth-TEXTFIELD_PADDING*2 - textWidth))/2*sx)/TWIPS_FACTOR);
				if (updatewidth)
					width = textWidth+TEXTFIELD_PADDING*2;
			}
			else
				autosizeposition = (int32_t((width-TEXTFIELD_PADDING*2) - textWidth)/2);
			linemutex->lock();
			for (auto it = textlines.begin(); it != textlines.end(); it++)
			{
				if ((*it).textwidth< textWidth)
					(*it).autosizeposition = (textWidth-(*it).textwidth)/2;
				else
					(*it).autosizeposition = 0;
			}
			linemutex->unlock();
			break;
		case AS_LEFT:
			autosizeposition = 0;
			if (updatewidth && !wordWrap)
				width = textWidth+TEXTFIELD_PADDING*2;
			break;
		default:
			autosizeposition = 0;
			break;
	}
	height = textHeight+TEXTFIELD_PADDING*2;
	geometryChanged();
}

ASFUNCTIONBODY_ATOM(TextField,_getWidth)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	asAtomHandler::setUInt(ret,th->width/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextField,_setWidth)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	assert_and_throw(argslen==1);
	if((th->width != asAtomHandler::toUInt(args[0])*TWIPS_FACTOR)
			&&  (asAtomHandler::toInt(args[0]) >= 0))
	{
		th->width=asAtomHandler::toUInt(args[0])*TWIPS_FACTOR;
		th->originalWidth=th->width;
		th->hasChanged=true;
		th->setNeedsTextureRecalculation();
		th->updateSizes();
		th->setSizeAndPositionFromAutoSize(false);
		th->width -= TEXTFIELD_PADDING*2;
		if(th->onStage && th->isVisible())
			th->requestInvalidation(wrk->getSystemState());
		th->legacy=false;
	}
}

ASFUNCTIONBODY_ATOM(TextField,_getHeight)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	// it seems that Adobe returns the textHeight when in autoSize mode
	if (th->autoSize != AS_NONE)
		asAtomHandler::setUInt(ret,th->textHeight/TWIPS_FACTOR);
	else
		asAtomHandler::setUInt(ret,th->height/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextField,_setHeight)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	assert_and_throw(argslen==1);
	if((th->autoSize == AS_NONE)
		&& (th->height != asAtomHandler::toUInt(args[0])*TWIPS_FACTOR)
			&&  (asAtomHandler::toInt(args[0]) >= 0))
	{
		th->height=asAtomHandler::toUInt(args[0])*TWIPS_FACTOR;
		th->hasChanged=true;
		th->setNeedsTextureRecalculation();
		th->updateSizes();
		th->setSizeAndPositionFromAutoSize();
		if(th->onStage && th->isVisible())
			th->requestInvalidation(th->getSystemState());
		th->legacy=false;
	}
	//else do nothing as the height is determined by autoSize
}

ASFUNCTIONBODY_ATOM(TextField,_getTextFieldX)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	switch (th->autoSize)
	{
		case AS_RIGHT:
		case AS_CENTER:
			DisplayObject::_getX(ret,wrk,obj,args,argslen);
			break;
		default:
			asAtomHandler::setNumber(ret, (th->originalXPosition+th->autosizeposition)/TWIPS_FACTOR);
			break;
	}
}
ASFUNCTIONBODY_ATOM(TextField,_setTextFieldX)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	DisplayObject::_setX(ret,wrk,obj,args,argslen);
	th->originalXPosition=asAtomHandler::toInt(args[0])*TWIPS_FACTOR;
}

ASFUNCTIONBODY_ATOM(TextField,_getEmbedFonts)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	asAtomHandler::setBool(ret, th->useOutlines);
}
ASFUNCTIONBODY_ATOM(TextField,_setEmbedFonts)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	ARG_CHECK(ARG_UNPACK(th->useOutlines));
}

ASFUNCTIONBODY_ATOM(TextField,_getTextWidth)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->needsActionScript3())
		asAtomHandler::setNumber(ret,number_t(th->textWidth)/TWIPS_FACTOR);
	else
		asAtomHandler::setUInt(ret,th->textWidth/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextField,_getTextHeight)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->needsActionScript3())
		asAtomHandler::setNumber(ret,number_t(th->textHeight)/TWIPS_FACTOR);
	else
		asAtomHandler::setUInt(ret,th->textHeight/TWIPS_FACTOR);
}

ASFUNCTIONBODY_ATOM(TextField,_getHtmlText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	ret = asAtomHandler::fromObject(abstract_s(wrk,th->toHtmlText()));
}

ASFUNCTIONBODY_ATOM(TextField,_setHtmlText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	tiny_string value;
	ARG_CHECK(ARG_UNPACK(value));
	th->setHtmlText(value);
	th->legacy=false;
}

ASFUNCTIONBODY_ATOM(TextField,_getText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	Locker l(*th->linemutex);
	ret = asAtomHandler::fromObject(abstract_s(wrk,th->getText()));
}

ASFUNCTIONBODY_ATOM(TextField,_setText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	assert_and_throw(argslen==1);
	th->updateText(asAtomHandler::toString(args[0],wrk));
	th->legacy=false;
}

ASFUNCTIONBODY_ATOM(TextField, appendText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	assert_and_throw(argslen==1);
	th->updateText(th->getText() + asAtomHandler::toString(args[0],wrk));
}

ASFUNCTIONBODY_ATOM(TextField,_getTextFormat)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	TextFormat *format=Class<TextFormat>::getInstanceS(wrk);

	format->color= asAtomHandler::fromUInt(th->textColor.toUInt());
	format->font = asAtomHandler::fromStringID(th->fontname);
	format->size = asAtomHandler::fromUInt(th->fontSize);
	format->leading = asAtomHandler::fromInt(th->leading/TWIPS_FACTOR);
	format->leftMargin = asAtomHandler::fromInt(th->leftMargin/TWIPS_FACTOR);
	format->rightMargin = asAtomHandler::fromInt(th->rightMargin/TWIPS_FACTOR);
	format->indent = asAtomHandler::fromInt(th->indent/TWIPS_FACTOR);
	switch (th->align)
	{
		case ALIGNMENT::AS_NONE:
			format->align = asAtomHandler::nullAtom;
			break;
		case ALIGNMENT::AS_LEFT:
			format->align = asAtomHandler::fromString(wrk->getSystemState(),"left");
			break;
		case ALIGNMENT::AS_CENTER:
			format->align = asAtomHandler::fromString(wrk->getSystemState(),"center");
			break;
		case ALIGNMENT::AS_RIGHT:
			format->align = asAtomHandler::fromString(wrk->getSystemState(),"right");
			break;
		case ALIGNMENT::AS_JUSTIFY:
			format->align = asAtomHandler::fromString(wrk->getSystemState(),"justify");
			break;
	}
	LOG(LOG_NOT_IMPLEMENTED, "getTextFormat is not fully implemeted");

	ret = asAtomHandler::fromObject(format);
}

ASFUNCTIONBODY_ATOM(TextField,_setTextFormat)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	_NR<TextFormat> tf;
	int beginIndex;
	int endIndex;

	if (th->loadedFrom->usesActionScript3 || argslen == 1)
	{
		ARG_CHECK(ARG_UNPACK(tf)(beginIndex, -1)(endIndex, -1));
	}
	else
	{
		if (argslen == 2)
		{
			ARG_CHECK(ARG_UNPACK(beginIndex)(tf)(endIndex, -1));
		}
		else
		{
			ARG_CHECK(ARG_UNPACK(beginIndex)(endIndex)(tf));
		}
	}

	if(beginIndex!=-1 || endIndex!=-1)
		LOG(LOG_NOT_IMPLEMENTED,"setTextFormat with beginIndex or endIndex");
	if (tf.isNull())
	{
		LOG(LOG_NOT_IMPLEMENTED,"setTextFormat with textformat null");
		return;
	}
	if(!asAtomHandler::isNull(tf->color))
		th->textColor = asAtomHandler::toUInt(tf->color);
	bool updatesizes = false;

	tiny_string align="left";
	if (!asAtomHandler::isNull(tf->align))
		align = asAtomHandler::toString(tf->align,wrk);
	ALIGNMENT newAlign = th->align;
	if(align == "none")
		newAlign = AS_NONE;
	else if (align == "left")
		newAlign = AS_LEFT;
	else if (align == "right")
		newAlign = AS_RIGHT;
	else if (align == "center")
		newAlign = AS_CENTER;
	if (th->align != newAlign)
	{
		th->align = newAlign;
		updatesizes = true;
	}
	if(!asAtomHandler::isNull(tf->font))
	{
		uint32_t fnt = asAtomHandler::toStringId(tf->font,wrk);
		if (fnt != th->fontname)
		{
			updatesizes = true;
			th->fontname = fnt;
			th->fontID = UINT32_MAX;
		}
	}
	if (!asAtomHandler::isNull(tf->size) && th->fontSize != asAtomHandler::toUInt(tf->size) && asAtomHandler::toUInt(tf->size)>0)
	{
		th->fontSize = asAtomHandler::toUInt(tf->size);
		updatesizes = true;
	}
	if (!asAtomHandler::isNull(tf->leading) && th->leading != asAtomHandler::toInt(tf->leading)*TWIPS_FACTOR)
	{
		th->leading = asAtomHandler::toInt(tf->leading)*TWIPS_FACTOR;
		updatesizes = true;
	}
	if (!asAtomHandler::isNull(tf->leftMargin) && th->leftMargin != asAtomHandler::toInt(tf->leftMargin)*TWIPS_FACTOR)
	{
		th->leftMargin = asAtomHandler::toInt(tf->leftMargin)*TWIPS_FACTOR;
		updatesizes = true;
	}
	if (!asAtomHandler::isNull(tf->rightMargin) && th->rightMargin != asAtomHandler::toInt(tf->rightMargin)*TWIPS_FACTOR)
	{
		th->rightMargin = asAtomHandler::toInt(tf->rightMargin)*TWIPS_FACTOR;
		updatesizes = true;
	}
	if (!asAtomHandler::isNull(tf->indent) && th->indent != asAtomHandler::toInt(tf->indent)*TWIPS_FACTOR)
	{
		th->indent = asAtomHandler::toInt(tf->indent)*TWIPS_FACTOR;
		updatesizes = true;
	}
	if (!asAtomHandler::isNull(tf->blockIndent) && th->blockIndent != asAtomHandler::toInt(tf->blockIndent)*TWIPS_FACTOR)
	{
		th->blockIndent = asAtomHandler::toInt(tf->blockIndent)*TWIPS_FACTOR;
		updatesizes = true;
	}
	if (updatesizes)
	{
		th->linemutex->lock();
		th->checkEmbeddedFont(th);
		if (th->wordWrap)
		{
			FormatText format(*th);
			// reset text to single line
			th->setText(th->getText(UINT32_MAX,true).raw_buf(),false,&format);
		}
		th->linemutex->unlock();
		th->updateSizes(true);
		th->setSizeAndPositionFromAutoSize(false);
		th->hasChanged=true;
		th->setNeedsTextureRecalculation();
	}

	LOG(LOG_NOT_IMPLEMENTED,"setTextFormat does not read all fields of TextFormat");
}

ASFUNCTIONBODY_ATOM(TextField,_getDefaultTextFormat)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	
	TextFormat* tf = Class<TextFormat>::getInstanceS(wrk);
	tf->font = asAtomHandler::fromStringID(th->fontname);
	tf->bold = th->isBold ? asAtomHandler::trueAtom : asAtomHandler::nullAtom;
	tf->italic = th->isItalic ? asAtomHandler::trueAtom : asAtomHandler::nullAtom;
	LOG(LOG_NOT_IMPLEMENTED,"getDefaultTextFormat does not get all fields of TextFormat");
	ret = asAtomHandler::fromObject(tf);
}

ASFUNCTIONBODY_ATOM(TextField,_setDefaultTextFormat)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	_NR<TextFormat> tf;

	ARG_CHECK(ARG_UNPACK(tf));

	if(!asAtomHandler::isNull(tf->color))
		th->textColor = asAtomHandler::toUInt(tf->color);
	if(!asAtomHandler::isNull(tf->font))
	{
		th->fontname = asAtomHandler::toStringId(tf->font,wrk);
		th->fontID = UINT32_MAX;
	}
	if (!asAtomHandler::isNull(tf->size) && asAtomHandler::toUInt(tf->size) > 0)
		th->fontSize = asAtomHandler::toUInt(tf->size);
	tiny_string align="left";
	if (!asAtomHandler::isNull(tf->align))
		align = asAtomHandler::toString(tf->align,wrk);
	ALIGNMENT newAlign = th->align;
	if(align == "none")
		newAlign = AS_NONE;
	else if (align == "left")
		newAlign = AS_LEFT;
	else if (align == "right")
		newAlign = AS_RIGHT;
	else if (align == "center")
		newAlign = AS_CENTER;
	th->isBold=asAtomHandler::toInt(tf->bold);
	th->isItalic=asAtomHandler::toInt(tf->italic);
	if (th->align != newAlign)
	{
		th->align = newAlign;
		th->updateSizes();
		th->setSizeAndPositionFromAutoSize();
		th->hasChanged=true;
		th->setNeedsTextureRecalculation();
	}
	LOG(LOG_NOT_IMPLEMENTED,"setDefaultTextFormat does not set all fields of TextFormat");
}

ASFUNCTIONBODY_ATOM(TextField, _getter_type)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->type == ET_READ_ONLY)
		ret = asAtomHandler::fromString(wrk->getSystemState(),"dynamic");
	else
		ret = asAtomHandler::fromString(wrk->getSystemState(),"input");
}

ASFUNCTIONBODY_ATOM(TextField, _setter_type)
{
	TextField* th=asAtomHandler::as<TextField>(obj);

	tiny_string value;
	ARG_CHECK(ARG_UNPACK(value));

	if (value == "dynamic")
	{
		th->type = ET_READ_ONLY;
		th->tabEnabled=asAtomHandler::falseAtom;
	}
	else if (value == "input")
	{
		th->type = ET_EDITABLE;
		th->tabEnabled=asAtomHandler::trueAtom;
	}
	else
		createError<ArgumentError>(wrk,kInvalidEnumError, "type");
}

ASFUNCTIONBODY_ATOM(TextField,_getCharIndexAtPoint)
{
//	TextField* th=asAtomHandler::as<TextField>(obj);
	number_t x;
	number_t y;
	ARG_CHECK(ARG_UNPACK(x) (y));
	LOG(LOG_NOT_IMPLEMENTED,"Textfield.getCharIndexAtPoint");

	asAtomHandler::setInt(ret,-1);
}


ASFUNCTIONBODY_ATOM(TextField,_getLineIndexAtPoint)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	number_t x;
	number_t y;
	ARG_CHECK(ARG_UNPACK(x) (y));

	Locker l(*th->linemutex);
	int32_t Ymin = 0;
	int32_t Ymax = 0;
	for (uint32_t i=0; i<th->getLineCount(); i++)
	{
		Ymax+=th->textlines[i].height;
		
		if (x > th->textlines[i].autosizeposition && x <= th->textlines[i].autosizeposition+th->textlines[i].textwidth &&
		    y > Ymin && y <= Ymax)
		{
			asAtomHandler::setInt(ret,i);
			return;
		}
		Ymin+=th->textlines[i].height;
	}
	asAtomHandler::setInt(ret,-1);
}

ASFUNCTIONBODY_ATOM(TextField,_getLineIndexOfChar)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	int32_t charIndex;
	ARG_CHECK(ARG_UNPACK(charIndex));

	if (charIndex < 0)
	{
		asAtomHandler::setInt(ret,-1);
		return;
	}

	Locker l(*th->linemutex);
	uint32_t firstCharOffset=0;
	for (uint32_t i=0; i < th->textlines.size(); ++i)
	{
		if (uint32_t(charIndex) >= firstCharOffset &&
		    uint32_t(charIndex) < firstCharOffset + th->textlines[i].text.numChars())
		{
			asAtomHandler::setInt(ret,i);
			return;
		}
		firstCharOffset+=th->textlines[i].text.numChars()+1; // add one for the \n
	}

	// testing shows that returns -1 on invalid index instead of
	// throwing RangeError
	asAtomHandler::setInt(ret,-1);
}

ASFUNCTIONBODY_ATOM(TextField,_getLineLength)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	int32_t lineIndex;
	ARG_CHECK(ARG_UNPACK(lineIndex));

	Locker l(*th->linemutex);
	if ((lineIndex < 0) || (lineIndex >= (int32_t)th->textlines.size()))
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}

	asAtomHandler::setInt(ret,th->textlines[lineIndex].text.numChars());
}

ASFUNCTIONBODY_ATOM(TextField,_getLineMetrics)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	int32_t  lineIndex;
	ARG_CHECK(ARG_UNPACK(lineIndex));

	Locker l(*th->linemutex);
	if ((lineIndex < 0) || (lineIndex >= (int32_t)th->textlines.size()))
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}

	ret = asAtomHandler::fromObject(Class<TextLineMetrics>::getInstanceS(wrk,
		th->textlines[lineIndex].autosizeposition/TWIPS_FACTOR,
		th->textlines[lineIndex].textwidth/TWIPS_FACTOR,
		th->textlines[lineIndex].height/TWIPS_FACTOR,
		0,// TODO:th->textlines[lineIndex].ascent,
		0,// TODO:th->textlines[lineIndex].descent,
		parseNumber(th->textlines[lineIndex].format.leading,th->getSystemState()->getSwfVersion()<11)));
}

ASFUNCTIONBODY_ATOM(TextField,_getLineOffset)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	int32_t  lineIndex;
	ARG_CHECK(ARG_UNPACK(lineIndex));

	Locker l(*th->linemutex);
	if ((lineIndex < 0) || (lineIndex >= (int32_t)th->textlines.size()))
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	uint32_t firstCharOffset=0;
	for (int32_t i=0; i < lineIndex; ++i)
	{
		firstCharOffset+=th->textlines[i].text.numChars()+1; // add one for the \n
	}

	asAtomHandler::setInt(ret,firstCharOffset);
}

ASFUNCTIONBODY_ATOM(TextField,_getLineText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	int32_t  lineIndex;
	ARG_CHECK(ARG_UNPACK(lineIndex));

	Locker l(*th->linemutex);
	if (lineIndex < 0 || lineIndex >= (int32_t)th->textlines.size())
	{
		createError<RangeError>(wrk,kParamRangeError);
		return;
	}
	ret = asAtomHandler::fromObject(abstract_s(wrk,th->textlines[lineIndex].text));
}

ASFUNCTIONBODY_ATOM(TextField,_getAntiAliasType)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->antiAliasType == AA_NORMAL)
		ret = asAtomHandler::fromString(wrk->getSystemState(),"normal");
	else
		ret = asAtomHandler::fromString(wrk->getSystemState(),"advanced");
}

ASFUNCTIONBODY_ATOM(TextField,_setAntiAliasType)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	tiny_string value;
	ARG_CHECK(ARG_UNPACK(value));

	if (value == "advanced")
	{
		th->antiAliasType = AA_ADVANCED;
		LOG(LOG_NOT_IMPLEMENTED, "TextField advanced antiAliasType not implemented");
	}
	else
		th->antiAliasType = AA_NORMAL;
}

ASFUNCTIONBODY_ATOM(TextField,_getGridFitType)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->gridFitType == GF_NONE)
		ret = asAtomHandler::fromString(wrk->getSystemState(),"none");
	else if (th->gridFitType == GF_PIXEL)
		ret = asAtomHandler::fromString(wrk->getSystemState(),"pixel");
	else
		ret = asAtomHandler::fromString(wrk->getSystemState(),"subpixel");
}

ASFUNCTIONBODY_ATOM(TextField,_setGridFitType)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	tiny_string value;
	ARG_CHECK(ARG_UNPACK(value));

	if (value == "none")
		th->gridFitType = GF_NONE;
	else if (value == "pixel")
		th->gridFitType = GF_PIXEL;
	else
		th->gridFitType = GF_SUBPIXEL;

	LOG(LOG_NOT_IMPLEMENTED, "TextField gridFitType not implemented");

}

ASFUNCTIONBODY_ATOM(TextField,_getLength)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	Locker l(*th->linemutex);
	asAtomHandler::setUInt(ret,th->getText().numChars());
}

ASFUNCTIONBODY_ATOM(TextField,_getNumLines)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	Locker l(*th->linemutex);
	asAtomHandler::setInt(ret,(int32_t)th->getLineCount());
}
ASFUNCTIONBODY_ATOM(TextField,_getSelectedText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->selectionBeginIndex == th->selectionEndIndex)
		ret = asAtomHandler::fromStringID(BUILTIN_STRINGS::EMPTY);
	else
	{
		Locker l(*th->linemutex);
		tiny_string text = th->getText();
		tiny_string selected = text.substr(th->selectionBeginIndex,th->selectionEndIndex-th->selectionBeginIndex);
		ret = asAtomHandler::fromString(wrk->getSystemState(),selected);
	}
}

ASFUNCTIONBODY_ATOM(TextField,_getMaxScrollH)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	asAtomHandler::setInt(ret,th->getMaxScrollH());
}

ASFUNCTIONBODY_ATOM(TextField,_getMaxScrollV)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	asAtomHandler::setInt(ret,th->getMaxScrollV());
}

ASFUNCTIONBODY_ATOM(TextField,_getBottomScrollV)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	
	Locker l(*th->linemutex);
	int32_t Ymin = 0;
	for (unsigned int k=1; k<th->getLineCount(); k++)
	{
		if (Ymin >= (int)th->height)
		{
			asAtomHandler::setInt(ret,(int32_t)k);
			return;
		}
		Ymin+=th->textlines[k-1].height;
	}
	asAtomHandler::setInt(ret,(int32_t)th->getLineCount() + 1);
}

ASFUNCTIONBODY_ATOM(TextField,_getRestrict)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	ASATOM_INCREF(th->restrictChars);
	ret=th->restrictChars;
}

ASFUNCTIONBODY_ATOM(TextField,_setRestrict)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	tiny_string restrictchars;
	ARG_CHECK(ARG_UNPACK(restrictchars));
	th->restrictChars=asAtomHandler::fromString(wrk->getSystemState(),restrictchars);
	if (!restrictchars.empty())
		LOG(LOG_NOT_IMPLEMENTED, "TextField restrict property");
}

ASFUNCTIONBODY_ATOM(TextField,_getTextInteractionMode)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	if (th->textInteractionMode == TI_NORMAL)
		ret = asAtomHandler::fromString(wrk->getSystemState(),"normal");
	else
		ret = asAtomHandler::fromString(wrk->getSystemState(),"selection");
}

ASFUNCTIONBODY_ATOM(TextField,_setSelection)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	ARG_CHECK(ARG_UNPACK(th->selectionBeginIndex) (th->selectionEndIndex));

	if (th->selectionBeginIndex < 0)
		th->selectionBeginIndex = 0;
	if (th->selectionEndIndex < 0)
		th->selectionEndIndex = 0;

	Locker l(*th->linemutex);
	tiny_string text = th->getText();
	if (th->selectionBeginIndex >= (int32_t)text.numChars())
		th->selectionBeginIndex = text.numChars();
	if (th->selectionEndIndex >= (int32_t)text.numChars())
		th->selectionEndIndex = text.numChars();

	th->caretIndex = th->selectionEndIndex;
	if (th->selectionBeginIndex > th->selectionEndIndex)
		std::swap(th->selectionBeginIndex,th->selectionEndIndex);


	LOG(LOG_NOT_IMPLEMENTED, "TextField selection will not be rendered");
}

ASFUNCTIONBODY_ATOM(TextField,_replaceSelectedText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	tiny_string newText;
	ARG_CHECK(ARG_UNPACK(newText));
	th->replaceText(th->selectionBeginIndex, th->selectionEndIndex, newText);
	th->selectionBeginIndex+=newText.numChars();
	th->caretIndex=th->selectionEndIndex=th->selectionBeginIndex;
}

ASFUNCTIONBODY_ATOM(TextField,_replaceText)
{
	TextField* th=asAtomHandler::as<TextField>(obj);
	int32_t begin;
	int32_t end;
	tiny_string newText;
	ARG_CHECK(ARG_UNPACK(begin) (end) (newText));
	th->replaceText(begin, end, newText);
}

void TextField::replaceText(unsigned int begin, unsigned int end, const tiny_string& newText)
{
	if (!styleSheet.isNull())
	{
		createError<ASError>(getInstanceWorker(),0,"Can not replace text on text field with a style sheet");
		return;
	}

	tiny_string text = getText();
	if (begin >= text.numChars())
	{
		text = text + newText;
	}
	else if (begin > end)
	{
		return;
	}
	else if (end >= text.numChars())
	{
		text = text.substr(0, begin) + newText;
	}
	else
	{
		text = text.substr(0, begin) + newText + text.substr(end, text.end());
	}
	linemutex->lock();
	setText(text.raw_buf());
	linemutex->unlock();
	textUpdated();
}

void TextField::getTextBounds(const tiny_string& txt,number_t &xmin,number_t &xmax,number_t &ymin,number_t &ymax)
{
	if (embeddedFont)
		scaling = 1.0f/1024.0f;
	getTextSizes(getSystemState(),FormatText(),nullptr,txt,xmax,ymax);
	xmin = autosizeposition;
	xmax += autosizeposition;
	ymin=0;
}

ASFUNCTIONBODY_ATOM(TextField,_getCharBoundaries)
{
	TextField* th=asAtomHandler::as<TextField>(obj);

	int32_t charIndex;
	ARG_CHECK(ARG_UNPACK(charIndex));

	Rectangle* rect = Class<Rectangle>::getInstanceSNoArgs(wrk);
	th->linemutex->lock();
	tiny_string text = th->getText();
	th->linemutex->unlock();
	if (charIndex >= 0 && charIndex < (int32_t)text.numChars())
	{
		number_t xmin=0,xmax=0,ymin=0,ymax=0;
		if (charIndex > 0)
			th->getTextBounds(text.substr(0,charIndex-1),xmin,xmax,ymin,ymax);
		number_t xmin2=0,xmax2=0,ymin2=0,ymax2=0;
		th->getTextBounds(text.substr(0,charIndex),xmin2,xmax2,ymin2,ymax2);
		rect->x = xmin/TWIPS_FACTOR;
		rect->y = ymin2/TWIPS_FACTOR;
		rect->width = (xmax2-xmax)/TWIPS_FACTOR;
		rect->height = (ymax2-ymin2)/TWIPS_FACTOR;
	}
	ret = asAtomHandler::fromObjectNoPrimitive(rect);
}
ASFUNCTIONBODY_ATOM(TextField,getFirstCharInParagraph)
{
	TextField* th=asAtomHandler::as<TextField>(obj);

	int32_t charIndex;
	ARG_CHECK(ARG_UNPACK(charIndex));

	LOG(LOG_NOT_IMPLEMENTED,"TextField.getFirstCharInParagraph always returns 0");
	ret = asAtomHandler::fromInt(0);
}
ASFUNCTIONBODY_ATOM(TextField,getParagraphLength)
{
	TextField* th=asAtomHandler::as<TextField>(obj);

	int32_t charIndex;
	ARG_CHECK(ARG_UNPACK(charIndex));

	LOG(LOG_NOT_IMPLEMENTED,"TextField.getParagraphLength always returns 0");
	ret = asAtomHandler::fromInt(0);
}

void TextField::afterSetLegacyMatrix()
{
	setupOriginalPosition();
	textUpdated();
}
void TextField::setupOriginalPosition()
{
	originalXPosition = tx;
	originalWidth = width;
}

void TextField::validateThickness(number_t /*oldValue*/)
{
	if (needsActionScript3())
		thickness = dmin(dmax(thickness, -200.), 200.);
}

void TextField::validateSharpness(number_t /*oldValue*/)
{
	if (needsActionScript3())
		sharpness = dmin(dmax(sharpness, -400.), 400.);
}

void TextField::validateScrollH(int32_t oldValue)
{
	int32_t maxScrollH = getMaxScrollH();
	if (scrollH > maxScrollH)
		scrollH = maxScrollH;
	hasChanged=true;
	setNeedsTextureRecalculation();

	if (onStage && (scrollH != oldValue) && isVisible())
		requestInvalidation(this->getSystemState());
}

void TextField::validateScrollV(int32_t oldValue)
{
	int32_t maxScrollV = getMaxScrollV();
	if (scrollV < 1)
		scrollV = 1;
	else if (scrollV > maxScrollV)
		scrollV = maxScrollV;
	hasChanged=true;
	setNeedsTextureRecalculation();

	if (onStage && (scrollV != oldValue) && isVisible())
		requestInvalidation(this->getSystemState());
}

int32_t TextField::getMaxScrollH()
{
	if (wordWrap || (textWidth <= width))
		return 0;
	else
		return textWidth;
}

int32_t TextField::getMaxScrollV()
{
	Locker l(*linemutex);
	if (getLineCount() <= 1)
		return 1;
	int32_t Ymax = 0;
	for (uint32_t i = 0; i < getLineCount(); i++)
	{
		Ymax+=textlines[i].height;
	}
	if (Ymax <= (int32_t)height)
		return 1;

	// one full page from the bottom
	int32_t pagesize=0;
	for (int k=(int)getLineCount()-1; k>=0; k--)
	{
		pagesize+=textlines[k].height;
		if (Ymax - pagesize > (int32_t)height)
		{
			return imin(k+1+1, getLineCount());
		}
	}
	return 1;
}

void TextField::updateSizes(bool updateformat)
{
	Locker l(invalidatemutex);
	uint32_t tw,th;
	tw = 0;
	th = 0;
	
	scaling = 1.0f/1024.0f;
	th=0;
	number_t w=0;
	number_t h=0;

	linemutex->lock();
	auto it = textlines.begin();
	while (it != textlines.end())
	{
		if (updateformat)
			(*it).format = FormatText(*this);
		FontTag* ef = nullptr;
		if ((*it).format.embeddedfontID != UINT32_MAX)
			ef = this->loadedFrom->getEmbeddedFontByID((*it).format.embeddedfontID);
		getTextSizes(getSystemState(),(*it).format,ef,(*it).text,w,h);
		(*it).textwidth=w;
		(*it).height=h;
		bool listchanged=false;
		uint32_t realwidth = width;
		if (!it->format.leftmargin.empty())
			realwidth -= parseNumber(it->format.leftmargin)*TWIPS_FACTOR;
		if (!it->format.rightmargin.empty())
			realwidth -= parseNumber(it->format.rightmargin)*TWIPS_FACTOR;
		if (it->format.bullet)
			realwidth -= BULLER_INDENT*TWIPS_FACTOR;
		if (wordWrap
			&& realwidth > TEXTFIELD_PADDING*2
			&& uint32_t(w) > realwidth-TEXTFIELD_PADDING*2)
		{
			// calculate lines for wordwrap
			tiny_string text =(*it).text;
			uint32_t c= text.rfind(" ");// TODO check for other whitespace characters
			while (c != tiny_string::npos && c != 0)
			{
				getTextSizes(getSystemState(),(*it).format,ef,text.substr(0,c),w,h);
				if (w <= realwidth-TEXTFIELD_PADDING*2)
				{
					if(w>tw)
						tw = w;
					(*it).textwidth=w;
					(*it).text = text.substr(0,c).removeWhitespace();
					textline t;
					t.autosizeposition=0;
					text = text.substr(c,UINT32_MAX);
					if (!it->format.leftmargin.empty())
						text = text.removeWhitespace();
					getTextSizes(getSystemState(),(*it).format,ef,text,w,h);
					t.text = text;
					t.textwidth=w;
					t.height=h;
					t.format= (*it).format;
					it = textlines.insert(++it,t);
					listchanged=true;
					if (uint32_t(w) <= realwidth-TEXTFIELD_PADDING*2)
					{
						if(w>tw)
							tw = w;
						break;
					}
					th+=h;
					c=text.numChars();
				}
				c= text.rfind(" ",c-1);// TODO check for other whitespace characters
			}
		}
		else if (w>tw)
			tw = w;
		if (!listchanged)
			it++;
		th+=h;
		if (it != textlines.end())
			th+=this->leading/TWIPS_FACTOR;
	}
	linemutex->unlock();
	if(w>tw)
		tw = w;
	textWidth=tw;
	textHeight=th;
}

tiny_string TextField::toHtmlText()
{
	pugi::xml_document doc;

	Locker l(*linemutex);
	//Split text into paragraphs and wraps them into <p> tags
	int openParagraph=0;
	pugi::xml_node node=doc;
	std::stack<FormatText> formatstack;
	FormatText prevformat;
	FormatText lastformat;
	bool firstline=true;
	uint32_t prevlinebreaks=0;
	bool mergetext=true;
	for (auto it = textlines.begin(); it != textlines.end(); it++)
	{
		bool ignoretext=false;
		FormatText& format = (*it).format;
		pugi::xml_node prevnode = node;
		while (!formatstack.empty())
		{
			prevformat = formatstack.top();
			if (format.level < prevformat.level)
			{
				formatstack.pop();
				prevnode = prevnode.parent();
			}
			else
				break;
		}
		pugi::xml_node startnode = doc;
		bool islastline = it == textlines.end()-1;
		if ((firstline || it->needsnewline || prevlinebreaks || format.bullet) && (
			!format.blockindent.empty()
			|| !format.blockindent.empty()
			|| !format.indent.empty()
			|| !format.leading.empty()
			|| !format.leftmargin.empty()
			|| !format.rightmargin.empty()
			|| !format.tabstops.empty()
																  ))
		{
			startnode = node = doc.append_child("TEXTFORMAT");
			formatstack.push(format);
			if (!format.blockindent.empty())
				node.append_attribute("BLOCKINDENT").set_value(format.blockindent.raw_buf());
			if (!format.rightmargin.empty())
				node.append_attribute("RIGHTMARGIN").set_value(format.rightmargin.raw_buf());
			if (!format.indent.empty())
				node.append_attribute("INDENT").set_value(format.indent.raw_buf());
			if (!format.leftmargin.empty())
				node.append_attribute("LEFTMARGIN").set_value(format.leftmargin.raw_buf());
			if (!format.leading.empty())
				node.append_attribute("LEADING").set_value(format.leading.raw_buf());
			if (!format.tabstops.empty())
				node.append_attribute("TABSTOPS").set_value(format.tabstops.raw_buf());
		}
		bool setfont = false;
		if (format.bullet)
		{
			mergetext=false;
			setfont=true;
			node = startnode.append_child("LI");
			formatstack.push(format);
		}
		else
		{
			if ((!this->multiline || !format.paragraph) && condenseWhite && (*it).text.empty())
				continue;
			if (openParagraph==0
				|| it->needsnewline
				|| (islastline && openParagraph>1)
				|| (format.paragraph != prevformat.paragraph)
				|| (prevlinebreaks && !it->text.empty())
				|| (!mergetext)
				)
			{
				if (((!islastline || firstline) && openParagraph==0)
					|| (format.paragraph != prevformat.paragraph)
					|| (islastline && openParagraph>1)
					|| (it->needsnewline)
					|| (prevlinebreaks && !it->text.empty())
					|| (!mergetext)
					)
				{
					openParagraph++;
					setfont=true;
					tiny_string parentname = node.parent().name();
					if (format.paragraph && parentname=="FONT")
					{
						// it seems adobe merges text when adding paragraph inside font tag, but still closes the current paragraph?!?
						tiny_string t = node.text().as_string();
						t += (*it).text;
						node.text().set(t.raw_buf());
						ignoretext=true;
						setfont=false;
						node=startnode;
					}
					else
					{
						node = startnode.append_child("P");
						formatstack.push(format);
						switch (format.align)
						{
							case ALIGNMENT::AS_NONE:
							case ALIGNMENT::AS_LEFT:
								node.append_attribute("ALIGN").set_value("LEFT");
								break;
							case ALIGNMENT::AS_CENTER:
								node.append_attribute("ALIGN").set_value("CENTER");
								break;
							case ALIGNMENT::AS_RIGHT:
								node.append_attribute("ALIGN").set_value("RIGHT");
								break;
							default:
								break;
						}
					}
				}
			}
		}
		bool fontchanged = format.font!=BUILTIN_STRINGS::EMPTY && (format.font != prevformat.font || !(format.fontColor == prevformat.fontColor) || format.fontSize != prevformat.fontSize);
		bool needsbold=false;
		bool needsitalic=false;
		bool needsunderline=false;
		bool needsurl=false;
		if (setfont || fontchanged)
		{
			bool addFontTag = true;
			if (!setfont && fontchanged)
			{
				if (format.level==prevformat.level)
				{
					if (formatstack.size() > 1)
					{
						formatstack.pop();
						FormatText tmpformat = formatstack.top();
						addFontTag = format.font != tmpformat.font || !(format.fontColor == tmpformat.fontColor) || format.fontSize != tmpformat.fontSize;
						formatstack.push(tmpformat);
						if (!addFontTag)
							node = prevnode.parent().append_child(pugi::node_pcdata);
					}
				}
			}
			if (addFontTag)
			{
				if (!it->needsnewline && !format.paragraph && !format.bullet &&
					(prevformat.bold || prevformat.italic || prevformat.underline || !prevformat.url.empty() || !prevformat.target.empty()))
				{
					if (format.level>=prevformat.level)
					{
						if (prevformat.bold == lastformat.bold)
							needsbold=prevformat.bold;
						if (prevformat.italic == lastformat.italic)
							needsitalic=prevformat.italic;
						if (prevformat.underline == lastformat.underline)
							needsunderline=prevformat.underline;
						if (prevformat.url == lastformat.url && prevformat.target == lastformat.target)
							needsurl=!prevformat.url.empty() || !prevformat.target.empty();
					}
					if (!prevlinebreaks)
						node = node.parent();
				}
				node = node.append_child("FONT");
				formatstack.push(format);
				ostringstream ss;
				ss << format.fontSize;
				if (setfont || format.font != lastformat.font)
					node.append_attribute("FACE").set_value(getSystemState()->getStringFromUniqueId(format.font).raw_buf());
				if (setfont || format.fontSize != lastformat.fontSize)
					node.append_attribute("SIZE").set_value(ss.str().c_str());
				if (setfont || !(format.fontColor == lastformat.fontColor))
					node.append_attribute("COLOR").set_value(format.fontColor.toString(false).uppercase().raw_buf());
				if (setfont || format.letterspacing != lastformat.letterspacing)
					node.append_attribute("LETTERSPACING").set_value(format.letterspacing);
				if (setfont || format.kerning != lastformat.kerning)
					node.append_attribute("KERNING").set_value(format.kerning);
			}
		}
		if (format.url != prevformat.url || format.target != prevformat.target || needsurl)
		{
			if (!needsurl && !prevformat.url.empty())
				node = node.parent();
			if (!format.url.empty() || needsurl)
			{
				node = node.append_child("A");
				formatstack.push(format);
				node.append_attribute("HREF").set_value(format.url.raw_buf());
				node.append_attribute("TARGET").set_value(format.target.raw_buf());
			}
			else if (!firstline && node.type() != pugi::node_null)
			{
				node = node.parent();
				mergetext=false;
			}
		}
		if (format.bold != prevformat.bold || (it->needsnewline && format.bold) || needsbold)
		{
			if (format.bold || needsbold)
			{
				node = node.append_child("B");
				formatstack.push(format);
			}
			else if (!firstline && node.type() != pugi::node_null)
			{
				if (!needsbold && lastformat.bold && !prevlinebreaks)
					node = node.parent();
				mergetext=false;
			}
		}
		if (format.italic != prevformat.italic || (it->needsnewline && format.italic) || needsitalic)
		{
			if (format.italic || needsitalic)
			{
				node = node.append_child("I");
				formatstack.push(format);
			}
			else if (!firstline && node.type() != pugi::node_null)
			{
				if (!needsitalic && lastformat.italic && !prevlinebreaks)
					node = node.parent();
				mergetext=false;
			}
		}
		if (format.underline != prevformat.underline || (it->needsnewline && format.underline) || needsunderline)
		{
			if (format.underline || needsunderline)
			{
				node = node.append_child("U");
				formatstack.push(format);
			}
			else if (!firstline && node.type() != pugi::node_null)
			{
				if (!needsunderline && lastformat.underline && !prevlinebreaks)
					node = node.parent();
				mergetext=false;
			}
		}
		if (!ignoretext)
		{
			tiny_string t = node.text().as_string();
			if (mergetext)
				t += (*it).text;
			else
			{
				node = node.append_child(pugi::node_pcdata);
				t = (*it).text;
			}
			node.text().set(t.raw_buf());
		}
		lastformat=format;
		prevlinebreaks=it->linebreaks;
		mergetext=!it->needsnewline || (firstline && it->format.paragraph);
		if (!mergetext)
			node = node.parent();
		firstline=false;
	}

	ostringstream buf;
	doc.print(buf,"\t",pugi::format_raw|pugi::format_no_escapes);
	tiny_string ret = tiny_string(buf.str());
	return ret;
}

void TextField::setHtmlText(const tiny_string& html)
{
	linemutex->lock();
	vector<tiny_string> oldtext;
	vector<FormatText> oldformats;
	if (this->isConstructed())
	{
		oldtext.reserve(textlines.size());
		oldformats.reserve(textlines.size());
		for (uint32_t i =0; i < textlines.size(); i++)
		{
			oldtext.push_back(textlines[i].text);
			oldformats.push_back(textlines[i].format);
		}
	}
	uint32_t swfversion = this->loadedFrom->version;
	HtmlTextParser parser(swfversion,condenseWhite,multiline,this->loadedFrom);
	parser.parseTextAndFormating(html, this);
	if(swfversion >= 8 && condenseWhite && isWhitespaceOnly(multiline))
		clear();
	if (swfversion >= 7 && !multiline && getLineCount()>1 && this->textlines.back().text.empty())
	{
		//more than one line and last line is empty => remove last line
		this->textlines.pop_back();
	}
	linemutex->unlock();

	isHtml=true;
	if (this->isConstructed() && !this->TextIsEqual(oldtext,oldformats))
	{
		hasChanged=true;
		setNeedsTextureRecalculation();
		textUpdated();
	}
}

std::string TextField::toDebugString() const
{
	std::string res = InteractiveObject::toDebugString();
	res += " \"";
	res += this->getText(0);
	res += "\";";
	char buf[100];
	sprintf(buf,"(%i) %5.2fx%5.2f %5.2f %d/%d %s",this->getLineCount(),textWidth/TWIPS_FACTOR,textHeight/TWIPS_FACTOR,autosizeposition,autoSize,align,getSystemState()->getStringFromUniqueId(fontname).raw_buf());
	res += buf;
	return res;
}

void TextField::updateText(const tiny_string& new_text)
{
	if (!hasChanged && getText() == new_text)
		return;
	linemutex->lock();
	FormatText format(*this);
	setText(new_text.raw_buf(),false,&format);
	linemutex->unlock();
	textUpdated();
}

void TextField::avm1SyncTagVar()
{
	if (!tagvarname.empty()
		&& tagvarname != "_url") // "_url" is readonly and always read from root movie, no need to update
	{
		if (tagvartarget && !inAVM1syncVar)
		{
			inAVM1syncVar=true;
			asAtom value=asAtomHandler::invalidAtom;
			number_t n;
			linemutex->lock();
			if (Integer::fromStringFlashCompatible(getText().raw_buf(),n,10,true))
				value = asAtomHandler::fromNumber(n);
			else
				value = asAtomHandler::fromString(getSystemState(),getText());
			linemutex->unlock();
			ASATOM_INCREF(value); // ensure that value is not destructed during AVM1SetVariable
			tagvartarget->as<MovieClip>()->AVM1SetVariable(tagvarname,value);
			ASATOM_DECREF(value);
			inAVM1syncVar=false;
		}
	}
}

void TextField::UpdateVariableBinding(asAtom v)
{
	inUpdateVarBinding = true;
	tiny_string s = asAtomHandler::toString(v,getInstanceWorker());
	if (!s.empty() && tag->isHTML())
		setHtmlText(s);
	else
		updateText(s);
	inUpdateVarBinding = false;
}

void TextField::afterLegacyInsert()
{
	if (!tagvarname.empty() && !getConstructIndicator())
	{
		tagvartarget = getParent();
		uint32_t finddot = tagvarname.rfind(".");
		if (finddot != tiny_string::npos)
		{
			tiny_string path = tagvarname.substr(0,finddot);
			tagvartarget = tagvartarget->AVM1GetClipFromPath(path);
			tagvarname = tagvarname.substr(finddot+1,tagvarname.numChars()-(finddot+1));
		}
		while (tagvartarget)
		{
			if (tagvartarget->is<MovieClip>())
			{
				tagvartarget->as<MovieClip>()->setVariableBinding(tagvarname,this);
				asAtom value = tagvartarget->as<MovieClip>()->getVariableBindingValue(tagvarname);
				if (asAtomHandler::isValid(value) && !asAtomHandler::isUndefined(value))
				{
					UpdateVariableBinding(value);
				}
				ASATOM_DECREF(value);
				break;
			}
			tagvartarget = tagvartarget->getParent();
		}
		if (tagvartarget)
		{
			tagvartarget->incRef();
			tagvartarget->addStoredMember();
		}
	}
	if (!loadedFrom->usesActionScript3 && !getConstructIndicator())
	{
		setConstructIndicator();
		constructionComplete();
		afterConstruction();
	}
	avm1SyncTagVar();
	InteractiveObject::afterLegacyInsert();
}

void TextField::afterLegacyDelete(bool inskipping)
{
	if (!tagvarname.empty() && !inskipping)
	{
		if (tagvartarget)
		{
			tagvartarget->as<MovieClip>()->setVariableBinding(tagvarname,nullptr);
			tagvartarget->removeStoredMember();
			tagvartarget=nullptr;
		}
	}
}

void TextField::lostFocus()
{
	SDL_StopTextInput();
	getSystemState()->removeJob(this);
	caretblinkstate = false;
	hasChanged=true;
	setNeedsTextureRecalculation();
	if(onStage && isVisible())
		requestInvalidation(this->getSystemState());
}

void TextField::gotFocus()
{
	if (this->type != ET_EDITABLE)
		return;
	SDL_StartTextInput();
	getSystemState()->addTick(500,this);
}

void TextField::textInputChanged(const tiny_string &newtext)
{
	if (this->type != ET_EDITABLE)
		return;
	linemutex->lock();
	tiny_string tmptext = getText();
	linemutex->unlock();
	
	if (maxChars == 0 || tmptext.numChars()+newtext.numChars() <= uint32_t(maxChars))
	{
		if (caretIndex< 0)
			caretIndex=0;
		if (caretIndex < int(tmptext.numChars()))
			tmptext.replace(caretIndex,0,newtext);
		else
			tmptext+=newtext;
		caretIndex+= newtext.numChars();
	}
	this->updateText(tmptext);
}

void TextField::tick()
{
	if (this->type != ET_EDITABLE)
		return;
	if (this == getSystemState()->stage->getFocusTarget())
		caretblinkstate = !caretblinkstate;
	else
		caretblinkstate = false;
	hasChanged=true;
	setNeedsTextureRecalculation();
	
	if(onStage && isVisible())
		requestInvalidation(this->getSystemState());
}

void TextField::tickFence()
{
}

uint32_t TextField::getTagID() const
{
	return tag ? tag->getId() : UINT32_MAX;
}

bool TextField::isFocusable(bool fromMouse)
{
	return selectable || !fromMouse;
}

int TextField::getTextCharCount()
{
	Locker l(*linemutex);
	return getText().numChars();
}

void TextField::textUpdated()
{
	// Don't sync the bound variable if we're updating the binding.
	if (!inUpdateVarBinding)
		avm1SyncTagVar();
	scrollH = 0;
	scrollV = 1;
	linemutex->lock();
	checkEmbeddedFont(this);
	linemutex->unlock();
	updateSizes();
	setSizeAndPositionFromAutoSize();
	setNeedsTextureRecalculation();
	hasChanged=true;

	if(onStage && isVisible())
		requestInvalidation(this->getSystemState());
	else
		requestInvalidationFilterParent(this->getSystemState());
}

void TextField::requestInvalidation(InvalidateQueue* q, bool forceTextureRefresh)
{
	if (!tokensEmpty())
		TokenContainer::requestInvalidation(q,forceTextureRefresh);
	else
	{
		requestInvalidationFilterParent(q);
		q->addToInvalidateQueue(this);
	}
}

void TextField::defaultEventBehavior(_R<Event> e)
{
	if (this->type != ET_EDITABLE && e->type == "keyDown")
	{
		KeyboardEvent* ev = e->as<KeyboardEvent>();
		const LSModifier& modifiers = ev->getModifiers();
		if (modifiers == LSModifier::None)
		{
			switch (ev->getKeyCode())
			{
				case AS3KEYCODE_BACKSPACE:
					linemutex->lock();
					if (!this->getText().empty() && caretIndex > 0)
					{
						caretIndex--;
						tiny_string tmptext = getText();
						if (caretIndex < int(tmptext.numChars()))
							tmptext.replace(caretIndex,1,"");
						else
							tmptext = tmptext.substr(0,tmptext.numChars()-1);
						setText(tmptext.raw_buf());
						linemutex->unlock();
						textUpdated();
					}
					else
						linemutex->unlock();
					break;
				case AS3KEYCODE_LEFT:
					if (this->caretIndex > 0)
						this->caretIndex--;
					break;
				case AS3KEYCODE_RIGHT:
					linemutex->lock();
					if (this->caretIndex < int(this->getText().numChars()))
						this->caretIndex++;
					linemutex->unlock();
					break;
				default:
					break;
			}
		}
		else
		{
			bool handled = false;
			switch (ev->getKeyCode())
			{
				case AS3KEYCODE_V:
					if (modifiers & LSModifier::Ctrl)
					{
						textInputChanged(tiny_string(SDL_GetClipboardText()));
						handled = true;
					}
					break;
				default:
					break;
			}
			if (!handled)
				LOG(LOG_NOT_IMPLEMENTED,"TextField keyDown event handling for modifier "<<modifiers<<" and char code "<<hex<<ev->getCharCode());
		}
	}
	else if (e->type =="mouseDown")
	{
		if (this->isHtml && !this->textlines.empty())
		{
			MouseEvent* ev = e->as<MouseEvent>();
			int xpos=0,ypos=0;
			tiny_string url;
			auto it = textlines.begin();
			while (it != textlines.end())
			{
				if (!it->format.url.empty()
					&& ypos <= ev->localY*TWIPS_FACTOR
					&& ypos+it->height > ev->localY*TWIPS_FACTOR
					&& xpos <= ev->localX*TWIPS_FACTOR
					&& xpos+it->textwidth > ev->localX*TWIPS_FACTOR  )
				{
					url = it->format.url;
					break;
				}
				xpos += it->textwidth;
				uint32_t curparagraph = it->format.paragraph;
				int curheight = it->height * (it->linebreaks+1);
				++it;
				if (it == textlines.end())
					break;
				if (it->format.paragraph != curparagraph)
				{
					xpos = 0;
					ypos += curheight;
					if (ypos > ev->localY*TWIPS_FACTOR)
						break;
				}
			}
			if (!url.empty())
			{
				if (this->needsActionScript3())
				{
					LOG(LOG_NOT_IMPLEMENTED,"[TextField] click on URL:"<<url);
				}
				else
				{
					if (url.startsWith("asfunction:"))
					{
						tiny_string funcname = url.substr_bytes(11,url.numBytes()-11);
						tiny_string arg;
						uint32_t split = funcname.findFirst(",");
						if (split != tiny_string::npos)
						{
							arg = funcname.substr(split+1,tiny_string::npos);
							funcname = funcname.substr(0,split);
						}
						if (!funcname.empty())
						{
							asAtom func = asAtomHandler::invalidAtom;
							multiname m(nullptr);
							m.name_type = multiname::NAME_STRING;
							m.name_s_id = getSystemState()->getUniqueStringId(funcname);
							m.isAttribute = false;
							asAtom obj = asAtomHandler::fromObject(this);
							if (getParent())
							{
								DisplayObject* clip = getParent();
								uint32_t pathindex = funcname.findLast(".");
								if (pathindex != tiny_string::npos)
								{
									tiny_string path = funcname.substr(0,pathindex);
									clip = getParent()->AVM1GetClipFromPath(path);
									m.name_s_id = getSystemState()->getUniqueStringId(funcname.substr(pathindex+1,tiny_string::npos));
								}
								if (clip)
								{
									clip->AVM1getVariableByMultiname(func,m,GET_VARIABLE_OPTION::NONE,getInstanceWorker(),false);
									obj = asAtomHandler::fromObject(clip);
								}
							}
							if (!asAtomHandler::isValid(func))
							{
								AVM1getVariableByMultiname(func,m,GET_VARIABLE_OPTION::NONE,getInstanceWorker());
								obj = asAtomHandler::fromObject(this);
							}
							if (!asAtomHandler::isValid(func))
							{
								this->getSystemState()->avm1global->getVariableByMultiname(func,m,GET_VARIABLE_OPTION::NONE,getInstanceWorker());
								obj = asAtomHandler::fromObject(this->getSystemState()->avm1global);
							}

							if (asAtomHandler::is<IFunction>(func))
							{
								asAtom ret = asAtomHandler::invalidAtom;
								asAtom args = arg.empty() ? asAtomHandler::undefinedAtom : asAtomHandler::fromString(getSystemState(),arg);
								asAtomHandler::callFunction(func,getInstanceWorker(),ret,obj,&args,1,false);
								ASATOM_DECREF(ret);
							}
							ASATOM_DECREF(func);
						}
					}
					else
						LOG(LOG_ERROR,"[TextField] click on invalid URL:"<<url);
				}
			}
		}
	}
}

IDrawable* TextField::invalidate(bool smoothing)
{
	Locker l(invalidatemutex);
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
	if (!tokens.filltokens)
		tokens.filltokens = _MR(new tokenListRef());
	scaling = 1.0f/1024.0f/20.0f;
	if ( this->background)
	{
		fillstyleBackgroundColor.FillStyleType=SOLID_FILL;
		fillstyleBackgroundColor.Color=this->backgroundColor;
		tokens.filltokens->tokens.push_back(GeomToken(SET_FILL).uval);
		tokens.filltokens->tokens.push_back(GeomToken(fillstyleBackgroundColor).uval);
		tokens.filltokens->tokens.push_back(GeomToken(MOVE).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(bxmin/scaling, bymin/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(bxmin/scaling, (bymax-bymin)/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2((bxmax-bxmin)/scaling, (bymax-bymin)/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2((bxmax-bxmin)/scaling, bymin/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(bxmin/scaling, bymin/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(CLEAR_FILL).uval);
	}
	if (this->border)
	{
		lineStyleBorder.Color=this->borderColor;
		lineStyleBorder.Width=0;//hairline
		tokens.filltokens->tokens.push_back(GeomToken(SET_STROKE).uval);
		tokens.filltokens->tokens.push_back(GeomToken(lineStyleBorder).uval);
		tokens.filltokens->tokens.push_back(GeomToken(MOVE).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(bxmin/scaling, bymin/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(bxmin/scaling, (bymax-bymin)/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2((bxmax-bxmin)/scaling, (bymax-bymin)/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2((bxmax-bxmin)/scaling, bymin/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(bxmin/scaling, bymin/scaling)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(CLEAR_STROKE).uval);
	}
	if (this->caretblinkstate)
	{
		uint32_t tw=0;
		if (!getText().empty())
		{
			tiny_string tmptxt = getText().substr(0,caretIndex);
			number_t w,h;
			getTextSizes(getSystemState(),FormatText(),nullptr,tmptxt,w,h);
			tw = w;
			tw += autosizeposition/scaling;
		}
		else
		{
			tw += autosizeposition;
			tw /=scaling;
		}
		lineStyleCaret.Color=RGB(0,0,0);
		lineStyleCaret.Width=40;
		int ypadding = (bymax-bymin-2)/scaling;
		tokens.filltokens->tokens.push_back(GeomToken(SET_STROKE).uval);
		tokens.filltokens->tokens.push_back(GeomToken(lineStyleCaret).uval);
		tokens.filltokens->tokens.push_back(GeomToken(MOVE).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(tw, bymin/scaling+ypadding)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(STRAIGHT).uval);
		tokens.filltokens->tokens.push_back(GeomToken(Vector2(tw, (bymax-bymin)/scaling-ypadding)).uval);
		tokens.filltokens->tokens.push_back(GeomToken(CLEAR_STROKE).uval);
	}
	if (embeddedFont)
	{
		int32_t startposy = TEXTFIELD_PADDING+bymin+(embeddedFont->getAscent())*fontSize/1024*TWIPS_FACTOR;

		linemutex->lock();
		RGBA color(textColor.Red,textColor.Green,textColor.Blue,0xff);
		tokensVector* tk = &tokens;
		bool first = tk->empty();
		for (auto it = textlines.begin(); it != textlines.end(); it++)
		{
			if (startposy > (int32_t)this->height)
				break;
			if ((*it).text.empty())
			{
				startposy += (embeddedFont->getAscent()+embeddedFont->getDescent()+embeddedFont->getLeading())*fontSize/1024*TWIPS_FACTOR;
				continue;
			}
			if (!first)
				tk = tk->next = new tokensVector();

			first = false;
			int startposx = (TEXTFIELD_PADDING+autosizeposition+(*it).autosizeposition);
			if (it->format.bullet)
			{
				tiny_string bullet = tiny_string::fromChar(0x2022); // unicode bullet char
				tk = embeddedFont->fillTextTokens(*tk,bullet,(*it).format,color,leading,startposx,startposy);
				startposx += BULLER_INDENT*TWIPS_FACTOR;
				tk = tk->next = new tokensVector();
			}
			if (isPassword)
			{
				tiny_string pwtxt;
				for (uint32_t i = 0; i < (*it).text.numChars(); i++)
					pwtxt+="*";
				tk = embeddedFont->fillTextTokens(*tk,pwtxt,(*it).format,color,leading,startposx,startposy);
			}
			else
				tk = embeddedFont->fillTextTokens(*tk,(*it).text,(*it).format,color,leading,startposx,startposy);
			startposy += (embeddedFont->getAscent()+embeddedFont->getDescent()+embeddedFont->getLeading())*fontSize/1024*TWIPS_FACTOR;
		}
		linemutex->unlock();
		if (tokens.empty())
		{
			this->resetNeedsTextureRecalculation();
			return new RefreshableDrawable(x, y, ceil(width), ceil(height)
										   , matrix.getScaleX(), matrix.getScaleY()
										   , isMask, cacheAsBitmap
										   , getScaleFactor(), getConcatenatedAlpha()
										   , ct, smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode(),matrix);
		}
		// it seems that textfields are always rendered with subpixel smoothing when rendering to bitmap
		return TokenContainer::invalidate(smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,false,tokens);
	}
	if (this->type != ET_EDITABLE)
	{
		Locker l(*linemutex);
		if (getLineCount()==0)
		{
			this->resetNeedsTextureRecalculation();
			return new RefreshableDrawable(x, y, ceil(width), ceil(height)
										   , matrix.getScaleX(), matrix.getScaleY()
										   , isMask, cacheAsBitmap
										   , getScaleFactor(), getConcatenatedAlpha()
										   , ct, smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode(),matrix);
		}
	}
	if(width==0 || height==0)
	{
		this->resetNeedsTextureRecalculation();
		return new RefreshableDrawable(x, y, ceil(width), ceil(height)
									   , matrix.getScaleX(), matrix.getScaleY()
									   , isMask, cacheAsBitmap
									   , getScaleFactor(), getConcatenatedAlpha()
									   , ct, smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode(),matrix);
	}

	float xscale = getConcatenatedMatrix().getScaleX();
	float yscale = getConcatenatedMatrix().getScaleY();
	// use specialized Renderer from EngineData, if available, otherwise fallback to nanoVG
	IDrawable* res = this->getSystemState()->getEngineData()->getTextRenderDrawable(*this,matrix, x, y, ceil(width), ceil(height),
																					xscale,yscale,isMask,cacheAsBitmap, 1.0f,getConcatenatedAlpha(),
																					ColorTransformBase(),
																					smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode());
	if (res != nullptr)
		return res;
	res = new RefreshableDrawable(x,y, ceil(width), ceil(height)
								   , matrix.getScaleX(), matrix.getScaleY()
								   , isMask, cacheAsBitmap
								   , TWIPS_FACTOR, getConcatenatedAlpha()
								   , ct, smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,this->getBlendMode(),matrix);
	res->getState()->tokens.filltokens = tokens.filltokens;
	res->getState()->tokens.stroketokens = tokens.stroketokens;
	res->getState()->tokens.next = tokens.next;
	res->getState()->tokens.color = tokens.color;
	res->getState()->tokens.startMatrix = tokens.startMatrix;
	res->getState()->textdata = *this;
	res->getState()->renderWithNanoVG = true;
	this->resetNeedsTextureRecalculation();
	return res;

}
void TextField::refreshSurfaceState()
{
	linemutex->lock();
	getCachedSurface()->getState()->textdata = *this;
	linemutex->unlock();
}

void TextField::HtmlTextParser::parseTextAndFormating(const tiny_string& html,
						      TextData *dest)
{
	textdata = dest;
	if (!textdata)
		return;

	tiny_string rooted = html;
	if (condenseWhite)
	{
		// according to ruffle swf >= 8 condenses whitespace across html tags, so we condense whitspace later
		rooted = swfversion < 8 ? html.compactHTMLWhiteSpace(false) : html.trimLeft();
	}
	if (rooted.isWhiteSpaceOnly())
	 	return;
	uint32_t pos=0;
	// ensure <br> tags are properly parsed
	while ((pos = rooted.find("<br>",pos)) != tiny_string::npos)
		rooted.replace_bytes(pos,4,"<br />");
	pugi::xml_document doc;
	unsigned int options = pugi::parse_cdata | pugi::parse_escapes | pugi::parse_wconv_attribute | pugi::parse_eol | pugi::parse_fragment | pugi::parse_embed_pcdata;
	if ((dest->multiline && swfversion > 6) || swfversion>=8)
	{
		options |= pugi::parse_ws_pcdata;
		if (swfversion<8)
			options |= pugi::parse_ws_pcdata_single;
	}
	pugi::xml_parse_result result = doc.load_buffer(rooted.raw_buf(),rooted.numBytes(), options);
	if (result.status == pugi::status_ok)
	{
		textdata->clear();
		doc.traverse(*this);

		if (textdata->getLineCount() == 0
			&& !formatStack.empty()
			&& (formatStack.back().paragraph || formatStack.back().bullet)
			)
			textdata->appendFormatText("",formatStack.back(),swfversion,condenseWhite);
		bool needsadditionalline = rooted.endsWith("\n</p>")
								   || rooted.endsWith("\n</li>")
			;
		formatStack.erase(formatStack.begin(), formatStack.end());
		textdata->checklastline(needsadditionalline);
		if (needslinebreak)
			textdata->setNeedsNewLineToLastLine();
	}
	else
	{
		LOG(LOG_ERROR, "TextField HTML parser error:"<<rooted);
		LOG(LOG_ERROR, "Reason: " << result.description());
		LOG(LOG_ERROR, "Offset: " << result.offset);
		LOG(LOG_ERROR, "Text at offset: " << (rooted.raw_buf() + result.offset));
		return;
	}
}

bool TextField::HtmlTextParser::for_each(pugi::xml_node &node)
{
	if (!textdata)
		return true;

	currentDepth = depth();
	tiny_string name = node.name();
	name = name.lowercase();
	tiny_string v = node.value();
	tiny_string newtext;
	tiny_string parentname = node.parent().name();
	parentname = parentname.lowercase();
	if (currentDepth < prevDepth)
	{
		intextformat=false;
		for (int i = currentDepth; i < prevDepth; ++i)
			formatStack.pop_back();
	}
	if (node.type()==pugi::node_pcdata)
		mergetext=true;
	else if (currentDepth != prevDepth)
		mergetext=false;

	FormatText format;
	if (formatStack.empty())
	{
		format = FormatText(*textdata);
		if (swfversion < 8)
			format.align = AS_LEFT;
		formatStack.push_back(format);
	}
	format = formatStack.back();
	format.level=currentDepth;
	uint32_t index =v.find("&nbsp;");
	while (index != tiny_string::npos)
	{
		v.replace(index,6," ");
		index =v.find("&nbsp;",index);
	}
	newtext += v;
	bool emptycontent= node.children().begin() == node.children().end();
	bool addparagraphandlinebreak=false;
	if (name == "br" || name == "sbr") // adobe seems to interpret the unknown tag <sbr /> as <br> ?
	{
		mergetext=false;
		if (intextformat)
		{
			if (format.bullet)
				addparagraphandlinebreak=true;
			else
				format.paragraph = ++textdata->maxParagraphID;
		}
		textdata->appendLineBreak(currentDepth == prevDepth
								  ,((parentname=="textformat" || format.bullet) && strlen(node.parent().value())==0) || (node.previous_sibling().type() == pugi::node_null && node.next_sibling().type() == pugi::node_null)
								  ,format);
	}
	if (name == "p")
	{
		mergetext=false;
		format.paragraph= ++textdata->maxParagraphID;
		for (auto it=node.attributes_begin(); it!=node.attributes_end(); ++it)
		{
			tiny_string attrname = it->name();
			attrname = attrname.lowercase();
			tiny_string value = it->value();
			if (attrname == "align")
			{
				if (value == "left")
				{
					textdata->align = ALIGNMENT::AS_LEFT;
					format.align = ALIGNMENT::AS_LEFT;
				}
				if (value == "center")
				{
					textdata->align = ALIGNMENT::AS_CENTER;
					format.align = ALIGNMENT::AS_CENTER;
				}
				if (value == "right")
				{
					textdata->align = ALIGNMENT::AS_RIGHT;
					format.align = ALIGNMENT::AS_RIGHT;
				}
			}
			else
			{
				LOG(LOG_NOT_IMPLEMENTED,"TextField html tag <"<<name<<">: unsupported attribute:"<<attrname);
			}
		}
	}
	else if (name == "font")
	{
		if (format.paragraph)
			emptycontent=false;
		for (auto it=node.attributes_begin(); it!=node.attributes_end(); ++it)
		{
			tiny_string attrname = it->name();
			attrname = attrname.lowercase();
			if (attrname == "face")
				format.font = appdomain->getSystemState()->getUniqueStringId(it->value());
			else if (attrname == "size")
				format.fontSize = parseFontSize(it->value(), format.fontSize);
			else if (attrname == "color")
				format.fontColor = RGB(tiny_string(it->value()));
			else if (attrname == "kerning")
			{
				format.kerning = it->as_double();
				if (appdomain)
				{
					// it seems that adobe overwrites the kerning setting if it is an embedded font without kerning table
					FontTag* font = appdomain->getEmbeddedFont(appdomain->getSystemState()->getStringFromUniqueId(format.font));
					if (font && !font->hasKerning())
						format.kerning = 0;
				}
			}
			else if (attrname == "letterspacing")
			{
				format.letterspacing = it->as_double();
			}
			else
				LOG(LOG_NOT_IMPLEMENTED,"TextField html tag <font>: unsupported attribute:"<<attrname<<" "<<it->value());
		}
	}
	else if (name == "a")
	{
		for (auto it : node.attributes())
		{
			tiny_string attrname = it.name();
			attrname = attrname.lowercase();
			if (attrname == "href")
				format.url = it.value();
			else if (attrname == "target")
				format.target = it.value();
		}
	}
	else if (name == "b")
		format.bold = true;
	else if (name == "i")
		format.italic = true;
	else if (name == "u")
		format.underline = true;
	else if (name == "li")
	{
		if (format.paragraph
			|| format.bullet
			)
			addparagraphandlinebreak=true;
		textdata->setNeedsNewLineToLastLine();
		mergetext=false;
		format.bullet = true;
	}
	else if (name == "textformat")
	{
		if (mergetext && !newtext.empty())
		{
			textdata->appendTextToLastLine(newtext);
			newtext="";
		}
		// Adobe seems to ignore textformat tags not on root level except if it is the child of a textformat or font tag
		else if ((currentDepth==0)
			|| parentname=="textformat"
			|| parentname=="font"
			)
		{
			intextformat=true;
			for (auto it : node.attributes())
			{
				tiny_string attrname = it.name();
				tiny_string attrvalue = it.value();
				if (attrvalue=="0")
					continue;
				attrname = attrname.lowercase();
				if (attrname == "blockindent")
					format.blockindent = attrvalue;
				else if (attrname == "indent")
					format.indent = attrvalue;
				else if (attrname == "leading")
					format.leading = attrvalue;
				else if (attrname == "leftmargin")
					format.leftmargin = attrvalue;
				else if (attrname == "rightmargin")
					format.rightmargin = attrvalue;
				else if (attrname == "tabstops")
					format.tabstops = attrvalue;
			}
		}
		else
		{
			if (emptycontent && newtext.empty())
				textdata->appendLineBreak(false,true,format);
		}
	}
	else if (name == "img" || name == "span" ||  name == "tab")
	{
		LOG(LOG_NOT_IMPLEMENTED, "Unsupported tag in TextField: " << name);
	}
	if (!emptycontent)
		formatStack.push_back(format);
	if (swfversion < 8  && condenseWhite && newtext.removeWhitespace().empty())
		newtext="";
	if (!newtext.empty()
		|| (swfversion < 7 && (name == "p" || name == "li") && emptycontent)
		|| (((textdata->multiline && swfversion>=7)|| swfversion>=8)
			&& (emptycontent
				|| (name != "p" && name != "li" && name != "font"))))
	{
		textdata->appendFormatText(newtext.raw_buf(), format,swfversion,condenseWhite);
		mergetext=true;
	}
	if (addparagraphandlinebreak)
	{
		if (format.paragraph)
			format.bullet=false;
		else
			format.paragraph = ++textdata->maxParagraphID;
		textdata->appendLineBreak(true
								  ,true
								  ,format);
	}
	prevDepth = currentDepth;
	prevName = name;
	return true;
}

uint32_t TextField::HtmlTextParser::parseFontSize(const char* s,
						  uint32_t currentFontSize)
{
	if (!s)
		return currentFontSize;

	uint32_t basesize = 0;
	int multiplier = 1;
	if (s[0] == '+' || s[0] == '-')
	{
		// relative size
		basesize = currentFontSize;
		if (s[0] == '-')
			multiplier = -1;
		s++;
	}
	if (s[0]<'0'||s[0]>'9')
		return currentFontSize;

	int64_t size = basesize + multiplier*strtoll(s, nullptr, 10);
	if (size < 1)
		size = 1;
	if (size > 127)
		size = 127;
	
	return (uint32_t)size;
}

void TextFieldAutoSize::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("CENTER",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"center"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("LEFT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"left"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("NONE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"none"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("RIGHT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"right"),CONSTANT_TRAIT);
}

void TextFieldType::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("DYNAMIC",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"dynamic"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("INPUT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"input"),CONSTANT_TRAIT);
}

void TextFormatAlign::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->isReusable = true;
	c->setVariableAtomByQName("CENTER",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"center"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("END",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"end"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("JUSTIFY",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"justify"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("LEFT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"left"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("RIGHT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"right"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("START",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"start"),CONSTANT_TRAIT);
}

void TextFormat::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_SEALED);
	c->isReusable=true;
	REGISTER_GETTER_SETTER(c,align);
	REGISTER_GETTER_SETTER(c,blockIndent);
	REGISTER_GETTER_SETTER(c,bold);
	REGISTER_GETTER_SETTER(c,bullet);
	REGISTER_GETTER_SETTER(c,color);
	REGISTER_GETTER_SETTER(c,font);
	REGISTER_GETTER_SETTER(c,indent);
	REGISTER_GETTER_SETTER(c,italic);
	REGISTER_GETTER_SETTER(c,kerning);
	REGISTER_GETTER_SETTER(c,leading);
	REGISTER_GETTER_SETTER(c,leftMargin);
	REGISTER_GETTER_SETTER(c,letterSpacing);
	REGISTER_GETTER_SETTER(c,rightMargin);
	REGISTER_GETTER_SETTER(c,size);
	REGISTER_GETTER_SETTER(c,tabStops);
	REGISTER_GETTER_SETTER(c,target);
	REGISTER_GETTER_SETTER(c,underline);
	REGISTER_GETTER_SETTER(c,url);
	// not in spec, but available in adobe player
	REGISTER_GETTER_SETTER(c,display);
}

void TextFormat::finalize()
{
	ASATOM_REMOVESTOREDMEMBER(blockIndent);
	ASATOM_REMOVESTOREDMEMBER(bold);
	ASATOM_REMOVESTOREDMEMBER(bullet);
	ASATOM_REMOVESTOREDMEMBER(color);
	ASATOM_REMOVESTOREDMEMBER(indent);
	ASATOM_REMOVESTOREDMEMBER(italic);
	ASATOM_REMOVESTOREDMEMBER(kerning);
	ASATOM_REMOVESTOREDMEMBER(leading);
	ASATOM_REMOVESTOREDMEMBER(leftMargin);
	ASATOM_REMOVESTOREDMEMBER(letterSpacing);
	ASATOM_REMOVESTOREDMEMBER(rightMargin);
	if (tabStops)
		tabStops->removeStoredMember();
	tabStops.fakeRelease();
	ASATOM_REMOVESTOREDMEMBER(underline);
	ASATOM_REMOVESTOREDMEMBER(display);
	ASATOM_REMOVESTOREDMEMBER(align);
	ASATOM_REMOVESTOREDMEMBER(url);
	ASATOM_REMOVESTOREDMEMBER(target);
	ASATOM_REMOVESTOREDMEMBER(font);
	ASATOM_REMOVESTOREDMEMBER(size);
}

bool TextFormat::destruct()
{
	ASATOM_REMOVESTOREDMEMBER(blockIndent);
	blockIndent = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(bold);
	bold = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(bullet);
	bullet = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(color);
	color = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(indent);
	indent = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(italic);
	italic = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(kerning);
	kerning = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(leading);
	leading = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(leftMargin);
	leftMargin = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(letterSpacing);
	letterSpacing = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(rightMargin);
	rightMargin = asAtomHandler::nullAtom;
	if (tabStops)
		tabStops->removeStoredMember();
	tabStops.fakeRelease();
	ASATOM_REMOVESTOREDMEMBER(underline);
	underline = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(display);
	display = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(align);
	align = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(url);
	url = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(target);
	target = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(font);
	font = asAtomHandler::nullAtom;
	ASATOM_REMOVESTOREDMEMBER(size);
	size=asAtomHandler::nullAtom;
	return destructIntern();
}
void TextFormat::prepareShutdown()
{
	if (this->preparedforshutdown)
		return;
	ASObject::prepareShutdown();
	ASATOM_PREPARESHUTDOWN(blockIndent);
	ASATOM_PREPARESHUTDOWN(bold);
	ASATOM_PREPARESHUTDOWN(bullet);
	ASATOM_PREPARESHUTDOWN(color);
	ASATOM_PREPARESHUTDOWN(indent);
	ASATOM_PREPARESHUTDOWN(italic);
	ASATOM_PREPARESHUTDOWN(kerning);
	ASATOM_PREPARESHUTDOWN(leading);
	ASATOM_PREPARESHUTDOWN(leftMargin);
	ASATOM_PREPARESHUTDOWN(letterSpacing);
	ASATOM_PREPARESHUTDOWN(rightMargin);
	if (tabStops)
		tabStops->prepareShutdown();
	ASATOM_PREPARESHUTDOWN(underline);
	ASATOM_PREPARESHUTDOWN(display);
	ASATOM_PREPARESHUTDOWN(align);
	ASATOM_PREPARESHUTDOWN(url);
	ASATOM_PREPARESHUTDOWN(target);
	ASATOM_PREPARESHUTDOWN(font);
	ASATOM_PREPARESHUTDOWN(size);
}

ASFUNCTIONBODY_ATOM(TextFormat,_constructor)
{
	TextFormat* th=asAtomHandler::as<TextFormat>(obj);
	ARG_CHECK(ARG_UNPACK (th->font, asAtomHandler::nullAtom)
		(th->size,asAtomHandler::nullAtom)
		(th->color,asAtomHandler::nullAtom)
		(th->bold,asAtomHandler::nullAtom)
		(th->italic,asAtomHandler::nullAtom)
		(th->underline,asAtomHandler::nullAtom)
		(th->url,asAtomHandler::nullAtom)
		(th->target,asAtomHandler::nullAtom)
		(th->align,asAtomHandler::nullAtom)
		(th->leftMargin,asAtomHandler::nullAtom)
		(th->rightMargin,asAtomHandler::nullAtom)
		(th->indent,asAtomHandler::nullAtom)
		(th->leading,asAtomHandler::nullAtom));
	ASATOM_ADDSTOREDMEMBER(th->font);
	ASATOM_ADDSTOREDMEMBER(th->size);
	ASATOM_ADDSTOREDMEMBER(th->color);
	ASATOM_ADDSTOREDMEMBER(th->bold);
	ASATOM_ADDSTOREDMEMBER(th->italic);
	ASATOM_ADDSTOREDMEMBER(th->underline);
	ASATOM_ADDSTOREDMEMBER(th->url);
	ASATOM_ADDSTOREDMEMBER(th->target);
	ASATOM_ADDSTOREDMEMBER(th->align);
	ASATOM_ADDSTOREDMEMBER(th->leftMargin);
	ASATOM_ADDSTOREDMEMBER(th->rightMargin);
	ASATOM_ADDSTOREDMEMBER(th->indent);
	ASATOM_ADDSTOREDMEMBER(th->leading);
}

ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE_CB(TextFormat,align,asAtomHandler::nullAtom,onAlign)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,blockIndent,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,bold,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,bullet,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,color,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,font,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,indent,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,italic,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,kerning,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,leading,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,leftMargin,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,letterSpacing,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,rightMargin,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,size,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_CB(TextFormat,tabStops,onSetTabStops)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,target,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,underline,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,url,asAtomHandler::nullAtom)
ASFUNCTIONBODY_GETTER_SETTER_ATOMTYPE(TextFormat,display,asAtomHandler::nullAtom)

void TextFormat::onAlign(const asAtom& old)
{
	if (asAtomHandler::isNullOrUndefined(align)) // null/undefined are also allowed
		return;
	tiny_string a = asAtomHandler::toString(align,getInstanceWorker());
	if (a != "" && a != "center" && a != "end" && a != "justify" && 
	    a != "left" && a != "right" && a != "start")
	{
		align = old;
		createError<ArgumentError>(getInstanceWorker(),kInvalidEnumError, "align");
	}
}

void TextFormat::onSetTabStops(NullableRef<Array> old)
{
	LOG(LOG_NOT_IMPLEMENTED,"TextFormat.tabStops");
	if (old)
		old->removeStoredMember();
	if (tabStops)
		tabStops->addStoredMember();
}

TextFormat::TextFormat(ASWorker* wrk, Class_base* c):ASObject(wrk,c,T_OBJECT,SUBTYPE_TEXTFORMAT)
{
}

TextFormat::~TextFormat()
{
}

void StyleSheet::clearStyles()
{
	while (!styles.empty())
	{
		auto it =styles.begin();
		ASATOM_REMOVESTOREDMEMBER((*it).second);
		styles.erase(it);
	}
}

StyleSheet::StyleSheet(ASWorker* wrk, Class_base* c):EventDispatcher(wrk,c)
{
	subtype=SUBTYPE_STYLESHEET;
}

void StyleSheet::finalize()
{
	EventDispatcher::finalize();
	clearStyles();
}
bool StyleSheet::destruct()
{
	clearStyles();
	return EventDispatcher::destruct();
}
void StyleSheet::prepareShutdown()
{
	if (this->preparedforshutdown)
		return;
	EventDispatcher::prepareShutdown();
	clearStyles();
}
bool StyleSheet::countCylicMemberReferences(garbagecollectorstate& gcstate)
{
	bool ret = EventDispatcher::countCylicMemberReferences(gcstate);
	for (auto it = styles.begin(); it != styles.end(); it++)
		ret = asAtomHandler::getObject(it->second)->countAllCylicMemberReferences(gcstate) || ret;
	return ret;
}

void StyleSheet::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, EventDispatcher, CLASS_DYNAMIC_NOT_FINAL);
	c->setDeclaredMethodByQName("styleNames","",c->getSystemState()->getBuiltinFunction(_getStyleNames),GETTER_METHOD,true);
	c->setDeclaredMethodByQName("setStyle","",c->getSystemState()->getBuiltinFunction(setStyle),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("getStyle","",c->getSystemState()->getBuiltinFunction(getStyle),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("parseCSS","",c->getSystemState()->getBuiltinFunction(parseCSS),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("clear","",c->getSystemState()->getBuiltinFunction(parseCSS),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("transform","",c->getSystemState()->getBuiltinFunction(transform),NORMAL_METHOD,true);
}

ASFUNCTIONBODY_ATOM(StyleSheet,setStyle)
{
	StyleSheet* th=asAtomHandler::as<StyleSheet>(obj);
	tiny_string styleName;
	asAtom styleObject = asAtomHandler::invalidAtom;
	ARG_CHECK(ARG_UNPACK(styleName)(styleObject));

	ASObject* style = new_asobject(wrk);
	style->addStoredMember();
	ASObject* styleobj = asAtomHandler::getObject(styleObject);
	if (styleobj)
		style->copyValues(styleobj,wrk);
	auto it=th->styles.find(styleName);
	//NOTE: we cannot use the [] operator as References cannot be non initialized
	if(it!=th->styles.end()) //Style already exists
		it->second=asAtomHandler::fromObjectNoPrimitive(style);
	else
		th->styles.insert(make_pair(styleName,asAtomHandler::fromObjectNoPrimitive(style)));
}

ASFUNCTIONBODY_ATOM(StyleSheet,getStyle)
{
	StyleSheet* th=asAtomHandler::as<StyleSheet>(obj);
	tiny_string styleName;
	ARG_CHECK(ARG_UNPACK(styleName));
	auto it=th->styles.find(styleName);
	if(it!=th->styles.end()) //Style already exists
	{
		ASObject* style = new_asobject(wrk);
		ASObject* styleobj = asAtomHandler::getObject(it->second);
		assert(styleobj);
		style->copyValues(styleobj,wrk);
		ret = asAtomHandler::fromObjectNoPrimitive(style);
	}
	else
	{
		// Tested behaviour is to return an empty ASObject
		// instead of Null as is said in the documentation
		ret = asAtomHandler::fromObject(new_asobject(wrk));
	}
}

ASFUNCTIONBODY_ATOM(StyleSheet,_getStyleNames)
{
	StyleSheet* th=asAtomHandler::as<StyleSheet>(obj);
	assert_and_throw(argslen==0);
	Array* res=Class<Array>::getInstanceSNoArgs(wrk);
	map<tiny_string, asAtom>::const_iterator it=th->styles.begin();
	for(;it!=th->styles.end();++it)
		res->push(asAtomHandler::fromObject(abstract_s(wrk,it->first)));
	ret = asAtomHandler::fromObject(res);
}

ASFUNCTIONBODY_ATOM(StyleSheet,parseCSS)
{
	//StyleSheet* th=asAtomHandler::as<StyleSheet>(obj);
	tiny_string css;
	ARG_CHECK(ARG_UNPACK(css));
	LOG(LOG_NOT_IMPLEMENTED,"StyleSheet.parseCSS does nothing");
}

ASFUNCTIONBODY_ATOM(StyleSheet,clear)
{
	StyleSheet* th=asAtomHandler::as<StyleSheet>(obj);
	th->clearStyles();
}

ASFUNCTIONBODY_ATOM(StyleSheet,transform)
{
	//StyleSheet* th=asAtomHandler::as<StyleSheet>(obj);
	LOG(LOG_NOT_IMPLEMENTED,"StyleSheet.transform does not fill any TextFormat fields");
	TextFormat* tf = Class<TextFormat>::getInstanceSNoArgs(wrk);
	ret = asAtomHandler::fromObject(tf);
}

void StaticText::sinit(Class_base* c)
{
	CLASS_SETUP(c, DisplayObject, _constructorNotInstantiatable,CLASS_FINAL | CLASS_SEALED);
	c->setDeclaredMethodByQName("text","",c->getSystemState()->getBuiltinFunction(_getText),GETTER_METHOD,true);
}

IDrawable* StaticText::invalidate(bool smoothing)
{
	return TokenContainer::invalidate(smoothing ? SMOOTH_MODE::SMOOTH_SUBPIXEL : SMOOTH_MODE::SMOOTH_NONE,false,*this->tokens);
}

uint32_t StaticText::getTagID() const
{
	return tag ? tag->getId() : UINT32_MAX;
}
bool StaticText::boundsRect(number_t& xmin, number_t& xmax, number_t& ymin, number_t& ymax, bool visibleOnly)
{
	if (visibleOnly && !this->isVisible())
		return false;
	if (!tag)
		return false;
	xmin=tag->TextBounds.Xmin;
	xmax=tag->TextBounds.Xmax;
	ymin=tag->TextBounds.Ymin;
	ymax=tag->TextBounds.Ymax;
	return true;
}

_NR<DisplayObject> StaticText::hitTestImpl(const Vector2f& globalPoint, const Vector2f& localPoint, HIT_TYPE type, bool interactiveObjectsOnly)
{
	number_t xmin,xmax,ymin,ymax;

	if (tag && tag->UseFlashType)
	{
		// when using advanced text rendering, hittesting is done on the transformed bounds rect
		getBounds(xmin,xmax,ymin,ymax,getConcatenatedMatrix(false,false));
		if( xmin > globalPoint.x
			|| globalPoint.x > xmax
			|| ymin > globalPoint.y
			|| globalPoint.y > ymax)
		{
			return NullRef;
		}
		else
		{
			incRef();
			return _MNR(this);
		}
	}
	// TODO: Add an overload for RECT.
	if (!boundsRect(xmin,xmax,ymin,ymax,false))
		return NullRef;
	//TODO: Add a point intersect function to RECT, and use that instead.
	if( xmin > localPoint.x
		|| localPoint.x > xmax
		|| ymin > localPoint.y
		|| localPoint.y > ymax)
	{
		return NullRef;
	}
	else if (this->tokens->hitTest(getSystemState(),Vector2f(localPoint.x-xmin,localPoint.y-ymin),scaling,needsActionScript3()))
	{
		incRef();
		return _MNR(this);
	}
	return NullRef;
}

StaticText::StaticText(ASWorker* wrk, Class_base* c, tokensVector* tokens, DefineTextTag* _tag):DisplayObject(wrk,c)
	,TokenContainer(this, tokens, 1.0f/1024.0f/20.0f/20.0f)
	,tag(_tag)
{
	subtype=SUBTYPE_STATICTEXT;
}
void StaticText::afterLegacyInsert()
{
	constructionComplete(true);
	setConstructIndicator();
	afterConstruction(true);
}
ASFUNCTIONBODY_ATOM(StaticText,_getText)
{
	LOG(LOG_NOT_IMPLEMENTED,"flash.display.StaticText.text is not implemented");
	ret = asAtomHandler::fromString(wrk->getSystemState(),"");
}

void FontStyle::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("BOLD",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"bold"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("BOLD_ITALIC",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"boldItalic"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("ITALIC",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"italic"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("REGULAR",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"regular"),CONSTANT_TRAIT);
}

void FontType::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("DEVICE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"device"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("EMBEDDED",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"embedded"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("EMBEDDED_CFF",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"embeddedCFF"),CONSTANT_TRAIT);
}

void TextDisplayMode::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("CRT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"crt"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("DEFAULT",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"default"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("LCD",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"lcd"),CONSTANT_TRAIT);
}

void TextColorType::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("DARK_COLOR",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"dark"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("LIGHT_COLOR",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"light"),CONSTANT_TRAIT);
}

void GridFitType::sinit(Class_base* c)
{
	CLASS_SETUP_NO_CONSTRUCTOR(c, ASObject, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("NONE",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"none"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("PIXEL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"pixel"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("SUBPIXEL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"subpixel"),CONSTANT_TRAIT);
}

void TextInteractionMode::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_FINAL | CLASS_SEALED);
	c->setVariableAtomByQName("NORMAL",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"normal"),CONSTANT_TRAIT);
	c->setVariableAtomByQName("SELECTION",nsNameAndKind(),asAtomHandler::fromString(c->getSystemState(),"selection"),CONSTANT_TRAIT);
}

void TextLineMetrics::sinit(Class_base* c)
{
	CLASS_SETUP(c, ASObject, _constructor, CLASS_SEALED);
	REGISTER_GETTER_SETTER(c, ascent);
	REGISTER_GETTER_SETTER(c, descent);
	REGISTER_GETTER_SETTER(c, height);
	REGISTER_GETTER_SETTER(c, leading);
	REGISTER_GETTER_SETTER(c, width);
	REGISTER_GETTER_SETTER(c, x);
}

ASFUNCTIONBODY_ATOM(TextLineMetrics,_constructor)
{
	if (argslen == 0)
	{
		//Assume that the values were initialized by the C++
		//constructor
		return;
	}

	TextLineMetrics* th=asAtomHandler::as<TextLineMetrics>(obj);
	ARG_CHECK(ARG_UNPACK (th->x) (th->width) (th->height) (th->ascent) (th->descent) (th->leading));
}

ASFUNCTIONBODY_GETTER_SETTER(TextLineMetrics, ascent)
ASFUNCTIONBODY_GETTER_SETTER(TextLineMetrics, descent)
ASFUNCTIONBODY_GETTER_SETTER(TextLineMetrics, height)
ASFUNCTIONBODY_GETTER_SETTER(TextLineMetrics, leading)
ASFUNCTIONBODY_GETTER_SETTER(TextLineMetrics, width)
ASFUNCTIONBODY_GETTER_SETTER(TextLineMetrics, x)
