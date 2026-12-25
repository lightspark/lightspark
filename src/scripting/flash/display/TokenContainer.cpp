/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2012-2013  Alessandro Pignotti (a.pignotti@sssup.it)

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
#include "scripting/flash/display/TokenContainer.h"
#include "scripting/flash/display/flashdisplay.h"
#include "scripting/flash/display/GraphicsSolidFill.h"
#include "scripting/flash/display/GraphicsEndFill.h"
#include "scripting/flash/display/GraphicsPath.h"
#include "scripting/flash/display/DisplayObject.h"
#include "scripting/toplevel/Vector.h"
#include "swf.h"
#include "scripting/flash/display/BitmapData.h"
#include "parsing/tags.h"
#include "backends/rendering.h"
#include "scripting/flash/geom/flashgeom.h"
#include "scripting/flash/geom/Rectangle.h"
#include "backends/cachedsurface.h"
#include "backends/shapesbuilder.h"

using namespace lightspark;
using namespace std;

TokenContainer::TokenContainer(DisplayObject* _o) : owner(_o),tokens(nullptr)
  ,scaling(1.0),renderWithNanoVG(false)
{
}

TokenContainer::TokenContainer(DisplayObject* _o, tokensVector* _tokens, float _scaling) : owner(_o),tokens(_tokens)
	,scaling(_scaling),renderWithNanoVG(false)

{
}

/*! \brief Generate a vector of shapes from a SHAPERECORD list
* * \param cur SHAPERECORD list head
* * \param shapes a vector to be populated with the shapes */

void TokenContainer::FromShaperecordListToShapeVector(const std::vector<SHAPERECORD>& shapeRecords,
								  tokensVector& tokens, bool isGlyph,
								  const MATRIX& matrix,
								  const std::list<FILLSTYLE>& fillStyles,
								  const std::list<LINESTYLE2>& lineStyles,
								  const RECT& shapebounds)
{
	tokens.boundsRect = shapebounds;
	tokens.isFilled=true;
	Vector2f cursor;
	unsigned int color0=0;
	unsigned int color1=0;
	unsigned int linestyle=0;

	ShapesBuilder shapesBuilder;

	cursor.x= -shapebounds.Xmin;
	cursor.y= -shapebounds.Ymin;
	Vector2f p1(matrix.multiply2D(cursor));
	for(unsigned int i=0;i<shapeRecords.size();i++)
	{
		const SHAPERECORD* cur=&shapeRecords[i];
		if(cur->TypeFlag)
		{
			if(cur->StraightFlag)
			{
				cursor.x += cur->DeltaX;
				cursor.y += cur->DeltaY;
				Vector2f p2(matrix.multiply2D(cursor));
				shapesBuilder.extendOutline(p1, p2,linestyle);
				p1.x=p2.x;
				p1.y=p2.y;
			}
			else
			{
				cursor.x += cur->DeltaX;
				cursor.y += cur->DeltaY;
				Vector2f p2(matrix.multiply2D(cursor));
				cursor.x += cur->AnchorDeltaX;
				cursor.y += cur->AnchorDeltaY;
				Vector2f p3(matrix.multiply2D(cursor));

				shapesBuilder.extendOutlineCurve(p1, p2, p3,linestyle);
				p1.x=p3.x;
				p1.y=p3.y;
			}
		}
		else
		{
			shapesBuilder.endSubpathForStyles(color0, color1, linestyle,false);
			if(cur->StateMoveTo)
			{
				cursor.x= cur->DeltaX-shapebounds.Xmin;
				cursor.y= cur->DeltaY-shapebounds.Ymin;
				Vector2f tmp(matrix.multiply2D(cursor));
				p1.x = tmp.x;
				p1.y = tmp.y;
			}
			if(cur->StateLineStyle)
				linestyle = cur->LineStyle;
			if(cur->StateFillStyle1)
				color1=cur->FillStyle1;
			if(cur->StateFillStyle0)
				color0=cur->FillStyle0;
		}
	}

	shapesBuilder.outputTokens(fillStyles,lineStyles, tokens,isGlyph);
}
#define MORPH_CALC(res,start,end) res = float(start) * (1.0-curratiofactor) + float(end) * curratiofactor
void TokenContainer::FromDefineMorphShapeTagToShapeVector(DefineMorphShapeTag *tag, tokensVector& tokens, uint16_t ratio)
{
	Vector2 cursor_start;
	Vector2 cursor_end;
	unsigned int color0=0;
	unsigned int color1=0;
	unsigned int linestyle=0;

	ShapesBuilder shapesBuilder;
	float curratiofactor = float(ratio)/65535.0;
	MORPH_CALC(tokens.boundsRect.Xmin,tag->StartBounds.Xmin,tag->EndBounds.Xmin);
	MORPH_CALC(tokens.boundsRect.Xmax,tag->StartBounds.Xmax,tag->EndBounds.Xmax);
	MORPH_CALC(tokens.boundsRect.Ymin,tag->StartBounds.Ymin,tag->EndBounds.Ymin);
	MORPH_CALC(tokens.boundsRect.Ymax,tag->StartBounds.Ymax,tag->EndBounds.Ymax);
	int boundsx=tokens.boundsRect.Xmin;
	int boundsy=tokens.boundsRect.Ymin;
	auto itstart = tag->StartEdges.ShapeRecords.begin();
	auto itend = tag->EndEdges.ShapeRecords.begin();
	Vector2 p1(cursor_start.x - boundsx,cursor_start.y - boundsy);
	while (itstart != tag->StartEdges.ShapeRecords.end() && itend != tag->EndEdges.ShapeRecords.end())
	{
		const SHAPERECORD* curstart=&(*itstart);
		const SHAPERECORD* curend=&(*itend);
		if(curstart->TypeFlag)
		{
			if (!curend->TypeFlag)
			{
				if (curend->StateMoveTo)
				{
					cursor_end.x = curend->DeltaX;
					cursor_end.y = curend->DeltaY;
				}
				int moveX=0;
				int moveY=0;
				MORPH_CALC(moveX,cursor_start.x,cursor_end.x);
				MORPH_CALC(moveY,cursor_start.y,cursor_end.y);
				p1.x = moveX-boundsx;
				p1.y = moveY-boundsy;
				if(curstart->StraightFlag)
				{
					cursor_end.x += curstart->DeltaX;
					cursor_end.y += curstart->DeltaY;
				}
				else
				{
					cursor_end.x += curstart->DeltaX + curstart->AnchorDeltaX;
					cursor_end.y += curstart->DeltaY + curstart->AnchorDeltaY;
				}
			}
			else
			{
				int controlX;
				int controlY;
				int anchorX;
				int anchorY;
				if(curstart->StraightFlag)
				{
					if (curend->StraightFlag)
					{
						MORPH_CALC(controlX,cursor_start.x+curstart->DeltaX,cursor_end.x+curend->DeltaX);
						MORPH_CALC(controlY,cursor_start.y+curstart->DeltaY,cursor_end.y+curend->DeltaY);
						MORPH_CALC(anchorX,cursor_start.x+curstart->DeltaX,cursor_end.x+curend->DeltaX);
						MORPH_CALC(anchorY,cursor_start.y+curstart->DeltaY,cursor_end.y+curend->DeltaY);
						cursor_end.x += curend->DeltaX;
						cursor_end.y += curend->DeltaY;
					}
					else
					{
						MORPH_CALC(controlX,cursor_start.x+curstart->DeltaX/2.0,cursor_end.x+curend->DeltaX);
						MORPH_CALC(controlY,cursor_start.y+curstart->DeltaY/2.0,cursor_end.y+curend->DeltaY);
						MORPH_CALC(anchorX,cursor_start.x+curstart->DeltaX,cursor_end.x+curend->DeltaX+curend->AnchorDeltaX);
						MORPH_CALC(anchorY,cursor_start.y+curstart->DeltaY,cursor_end.y+curend->DeltaY+curend->AnchorDeltaY);
						cursor_end.x += curend->DeltaX + curend->AnchorDeltaX;
						cursor_end.y += curend->DeltaY + curend->AnchorDeltaY;
					}
					cursor_start.x += curstart->DeltaX;
					cursor_start.y += curstart->DeltaY;
				}
				else
				{
					if (curend->StraightFlag)
					{
						MORPH_CALC(controlX,cursor_start.x+curstart->DeltaX,cursor_end.x+curend->DeltaX/2.0);
						MORPH_CALC(controlY,cursor_start.y+curstart->DeltaY,cursor_end.y+curend->DeltaY/2.0);
						MORPH_CALC(anchorX,cursor_start.x+curstart->AnchorDeltaX,cursor_end.x+curend->DeltaX);
						MORPH_CALC(anchorY,cursor_start.y+curstart->AnchorDeltaY,cursor_end.y+curend->DeltaY);
						cursor_end.x += curend->DeltaX;
						cursor_end.y += curend->DeltaY;
					}
					else
					{
						MORPH_CALC(controlX,cursor_start.x+curstart->DeltaX,cursor_end.x+curend->DeltaX);
						MORPH_CALC(controlY,cursor_start.y+curstart->DeltaY,cursor_end.y+curend->DeltaY);
						MORPH_CALC(anchorX,cursor_start.x+curstart->AnchorDeltaX,cursor_end.x+curend->AnchorDeltaX);
						MORPH_CALC(anchorY,cursor_start.y+curstart->AnchorDeltaY,cursor_end.y+curend->AnchorDeltaY);
						cursor_end.x += curend->DeltaX + curend->AnchorDeltaX;
						cursor_end.y += curend->DeltaY + curend->AnchorDeltaY;
					}
					cursor_start.x += curstart->DeltaX + curstart->AnchorDeltaX;
					cursor_start.y += curstart->DeltaY + curstart->AnchorDeltaY;
				}
				if (controlX || controlY || anchorX || anchorY)
				{
					Vector2 p2(controlX-boundsx
							   ,controlY-boundsy);
					Vector2 p3(anchorX-boundsx
							   ,anchorY-boundsy);

					shapesBuilder.extendOutlineCurve(p1, p2, p3,linestyle);
					p1.x=p3.x;
					p1.y=p3.y;
				}
			}
		}
		else
		{
			shapesBuilder.endSubpathForStyles(color0, color1, linestyle,true);
			if (curend->TypeFlag)
				LOG(LOG_NOT_IMPLEMENTED,"MorphShape with StyleChanged start and Edge end:"<<tag->getId()<<" "<<(itstart-tag->StartEdges.ShapeRecords.begin()));
			if (curstart->StateMoveTo || curend->StateMoveTo)
			{
				if (curstart->StateMoveTo)
				{
					cursor_start.x = curstart->DeltaX;
					cursor_start.y = curstart->DeltaY;
				}
				if (curend->StateMoveTo)
				{
					cursor_end.x = curend->DeltaX;
					cursor_end.y = curend->DeltaY;
				}
				int moveX=0;
				int moveY=0;
				MORPH_CALC(moveX,cursor_start.x,cursor_end.x);
				MORPH_CALC(moveY,cursor_start.y,cursor_end.y);
				p1.x = moveX-boundsx;
				p1.y = moveY-boundsy;
			}
			if(curstart->StateLineStyle)
				linestyle = curstart->LineStyle;
			if(curstart->StateFillStyle1)
				color1=curstart->FillStyle1;
			if(curstart->StateFillStyle0)
				color0=curstart->FillStyle0;
		}
		itstart++;
		itend++;
	}
	shapesBuilder.outputMorphTokens(tag->MorphFillStyles.FillStyles,tag->MorphLineStyles.LineStyles2, tokens,ratio,tokens.boundsRect);
}

void TokenContainer::requestInvalidation(InvalidateQueue* q, bool forceTextureRefresh)
{
	if (this->tokensEmpty())
		return;
	owner->requestInvalidationFilterParent(q);
	
	if (forceTextureRefresh)
		owner->setNeedsTextureRecalculation();
	q->addToInvalidateQueue(owner);
}

bool TokenContainer::boundsRect(number_t& xmin, number_t& xmax, number_t& ymin, number_t& ymax, tokensVector* tk)
{
	if (!tk || tk->empty())
		return false;
	xmin = tk->boundsRect.Xmin;
	xmax = tk->boundsRect.Xmax;
	ymin = tk->boundsRect.Ymin;
	ymax = tk->boundsRect.Ymax;
	return true;
}

IDrawable* TokenContainer::invalidate(SMOOTH_MODE smoothing, bool fromgraphics, const tokensVector& tokens)
{
	number_t x,y;
	number_t width,height;
	number_t bxmin,bxmax,bymin,bymax;
	if(!owner->boundsRectWithoutChildren(bxmin,bxmax,bymin,bymax,false))
	{
		//No contents, nothing to do
		return nullptr;
	}
	MATRIX matrix = owner->getMatrix();
	bool isMask=false;
	MATRIX m;
	m.scale(matrix.getScaleX(),matrix.getScaleY());
	owner->computeBoundsForTransformedRect(bxmin,bxmax,bymin,bymax,x,y,width,height,m);

	if (isnan(width) || isnan(height))
	{
		// on stage with invalid contatenatedMatrix. Create a trash initial texture
		width = 1;
		height = 1;
	}

	if(width==0 || height==0)
		return nullptr;
	ColorTransformBase ct = owner->colorTransform;
	Rectangle* r = owner->scalingGrid.getPtr();
	if (!r && owner->getParent())
		r = owner->getParent()->scalingGrid.getPtr();
	
	if (owner->getSystemState()->getEngineData()->nvgcontext)
	{
		renderWithNanoVG=true;
		if (fromgraphics)
		{
			x=0;
			y=0;
		}
		else
		{
			x=bxmin;
			y=bymin;
		}
		owner->resetNeedsTextureRecalculation();
		IDrawable* ret = new RefreshableDrawable(x, y, ceil(width), ceil(height)
									   , matrix.getScaleX(), matrix.getScaleY()
									   , isMask, owner->cacheAsBitmap
									   , this->scaling, owner->getConcatenatedAlpha()
									   , ct, smoothing,owner->getBlendMode(),matrix);
		ret->getState()->tokens.filltokens = tokens.filltokens;
		ret->getState()->tokens.stroketokens = tokens.stroketokens;
		ret->getState()->tokens.next = tokens.next;
		ret->getState()->tokens.isGlyph = tokens.isGlyph;
		ret->getState()->tokens.color = tokens.color;
		ret->getState()->tokens.startMatrix = tokens.startMatrix;
		ret->getState()->tokens.boundsRect = tokens.boundsRect;
		if (r)
		{
			ret->getState()->scalingGrid = r->getRect();
			ret->getState()->scalingGrid.Xmin -= bxmin/TWIPS_FACTOR;
			ret->getState()->scalingGrid.Ymin -= bymin/TWIPS_FACTOR;
			ret->getState()->scalingGrid.Xmax -= bxmin/TWIPS_FACTOR;
			ret->getState()->scalingGrid.Ymax -= bymin/TWIPS_FACTOR;
		}
		ret->getState()->renderWithNanoVG = renderWithNanoVG;
		owner->resetNeedsTextureRecalculation();
		return ret;
	}
	else if (renderWithNanoVG)
	{
		// this was previously rendered with nanoVG but some condition has changed, so we need to recalculate the owners texture
		owner->setNeedsTextureRecalculation();
		renderWithNanoVG=false;
	}
#ifdef ENABLE_CAIRO
	number_t regpointx = 0.0;
	number_t regpointy = 0.0;
	if (fromgraphics)
	{
		// the tokens are generated from graphics, so we have to translate them to the registration point of the sprite/shape
		regpointx=bxmin;
		regpointy=bymin;
	}
	IDrawable* ret = new CairoTokenRenderer(tokens.filltokens,tokens.stroketokens,matrix
				, x, y, ceil(width), ceil(height)
				, matrix.getScaleX(), matrix.getScaleY()
				, isMask, owner->cacheAsBitmap
				, scaling,owner->getConcatenatedAlpha()
				, ct, smoothing ? SMOOTH_ANTIALIAS : SMOOTH_NONE,owner->getBlendMode(), regpointx, regpointy);
	ret->getState()->renderWithNanoVG = renderWithNanoVG;
	return ret;
#else
	return nullptr;
#endif
}

bool TokenContainer::hitTestImpl(const Vector2f& point, tokensVector* tk) const
{
	if (!tk)
		return false;

	return tk->hitTest(owner->getSystemState(),point,scaling,owner->needsActionScript3());
}

bool TokenContainer::boundsRectFromTokens(const tokensVector& tokens, float scaling, number_t& xmin, number_t& xmax, number_t& ymin, number_t& ymax)
{

	#define VECTOR_BOUNDS(v) \
		xmin=dmin(v.x-strokeWidth,xmin); \
		xmax=dmax(v.x+strokeWidth,xmax); \
		ymin=dmin(v.y-strokeWidth,ymin); \
		ymax=dmax(v.y+strokeWidth,ymax);

	if(tokens.size()==0)
		return false;

	xmin = numeric_limits<double>::infinity();
	ymin = numeric_limits<double>::infinity();
	xmax = -numeric_limits<double>::infinity();
	ymax = -numeric_limits<double>::infinity();

	bool hasContent = false;
	double strokeWidth = 0;
	if (tokens.filltokens)
	{
		auto it = tokens.filltokens->tokens.begin();
		while(it != tokens.filltokens->tokens.end())
		{
			GeomToken p(*it,false);
			switch(p.type)
			{
				case CURVE_CUBIC:
				{
					GeomToken p1(*(++it),false);
					VECTOR_BOUNDS(p1.vec);
				}
				// falls through
				case CURVE_QUADRATIC:
				{
					GeomToken p1(*(++it),false);
					VECTOR_BOUNDS(p1.vec);
				}
				// falls through
				case STRAIGHT:
				{
					hasContent = true;
				}
				// falls through
				case MOVE:
				{
					GeomToken p1(*(++it),false);
					VECTOR_BOUNDS(p1.vec);
					break;
				}
				case CLEAR_FILL:
				case CLEAR_STROKE:
				case FILL_KEEP_SOURCE:
					break;
				case SET_STROKE:
				{
					GeomToken p1(*(++it),false);
					strokeWidth = (double)(p1.lineStyle->Width);
					break;
				}
				case SET_FILL:
					it++;
					break;
				case FILL_TRANSFORM_TEXTURE:
					it+=6;
					break;
			}
			it++;
		}
	}
	if (tokens.stroketokens)
	{
		auto it2 = tokens.stroketokens->tokens.begin();
		while(it2 != tokens.stroketokens->tokens.end())
		{
			GeomToken p(*it2,false);
			switch(p.type)
			{
				case CURVE_CUBIC:
				{
					GeomToken p1(*(++it2),false);
					VECTOR_BOUNDS(p1.vec);
				}
				// falls through
				case CURVE_QUADRATIC:
				{
					GeomToken p1(*(++it2),false);
					VECTOR_BOUNDS(p1.vec);
				}
				// falls through
				case STRAIGHT:
				{
					hasContent = true;
				}
				// falls through
				case MOVE:
				{
					GeomToken p1(*(++it2),false);
					VECTOR_BOUNDS(p1.vec);
					break;
				}
				case CLEAR_FILL:
				case CLEAR_STROKE:
				case FILL_KEEP_SOURCE:
					break;
				case SET_STROKE:
				{
					GeomToken p1(*(++it2),false);
					strokeWidth = (double)(p1.lineStyle->Width);
					break;
				}
				case SET_FILL:
					it2++;
					break;
				case FILL_TRANSFORM_TEXTURE:
					it2+=6;
					break;
			}
			it2++;
		}
	}
	if(hasContent)
	{
		xmin = round(xmin*scaling);
		xmax = round(xmax*scaling);
		ymin = round(ymin*scaling);
		ymax = round(ymax*scaling);
	}
	return hasContent;

#undef VECTOR_BOUNDS
}

/* Find the size of the active texture (bitmap set by the latest SET_FILL). */
void TokenContainer::getTextureSize(TokenList& tokens, int *width, int *height)
{
	*width=0;
	*height=0;

	uint32_t lastindex=UINT32_MAX;
	for(uint32_t i=0;i<tokens.size();i++)
	{
		switch (GeomToken(tokens[i],false).type)
		{
			case SET_STROKE:
			case STRAIGHT:
			case MOVE:
				i++;
				break;
			case CURVE_QUADRATIC:
				i+=2;
				break;
			case CLEAR_FILL:
			case CLEAR_STROKE:
			case FILL_KEEP_SOURCE:
				break;
			case CURVE_CUBIC:
				i+=3;
				break;
			case FILL_TRANSFORM_TEXTURE:
				i+=6;
				break;
			case SET_FILL:
			{
				i++;
				const FILLSTYLE* style=GeomToken(tokens[i],false).fillStyle;
				const FILL_STYLE_TYPE& fstype=style->FillStyleType;
				if(fstype==REPEATING_BITMAP ||
					fstype==NON_SMOOTHED_REPEATING_BITMAP ||
					fstype==CLIPPED_BITMAP ||
					fstype==NON_SMOOTHED_CLIPPED_BITMAP)
				{
					lastindex=i;
				}
				break;
			}
		}
	}
	if (lastindex != UINT32_MAX)
	{
		const FILLSTYLE* style=GeomToken(tokens[lastindex],false).fillStyle;
		if (style->bitmap.isNull())
			return;
		*width=style->bitmap->getWidth();
		*height=style->bitmap->getHeight();
	}
}

TokenList::const_iterator beginGraphicsFill(TokenList::const_iterator it, ASWorker* wrk,Vector* v, bool& infill)
{
	it++;
	infill=true;
	const FILLSTYLE* style=GeomToken(*it,false).fillStyle;
	const FILL_STYLE_TYPE& fstype=style->FillStyleType;
	if (fstype == SOLID_FILL)
	{
		GraphicsSolidFill* f = Class<GraphicsSolidFill>::getInstanceSNoArgs(wrk);
		f->color =style->Color.Red<<16|style->Color.Green<<8|style->Color.Blue;
		f->alpha = style->Color.af();
		asAtom a=asAtomHandler::fromObjectNoPrimitive(f);
		v->append(a);
	}
	else
		LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for FillStyle Token type:"<<fstype);
	return it;
}
void endGraphicsFill(GraphicsPath** currentpath, bool& infill, Vector* v, ASWorker* wrk)
{
	if (*currentpath)
	{
		asAtom a=asAtomHandler::fromObjectNoPrimitive(*currentpath);
		v->append(a);
		*currentpath=nullptr;
	}
	if (infill)
	{
		GraphicsEndFill* f = Class<GraphicsEndFill>::getInstanceSNoArgs(wrk);
		asAtom a=asAtomHandler::fromObjectNoPrimitive(f);
		v->append(a);
		infill=false;
	}
}
TokenList::const_iterator addDrawCommand(GRAPHICSPATH_COMMANDTYPE cmd, int argcount, TokenList::const_iterator it, GraphicsPath** currentpath, ASWorker* wrk, const MATRIX& matrix, number_t scale)
{
	if (*currentpath==nullptr)
	{
		*currentpath = Class<GraphicsPath>::getInstanceSNoArgs(wrk);
		(*currentpath)->ensureValid();
	}
	asAtom c = asAtomHandler::fromInt(cmd);
	(*currentpath)->commands->append(c);
	for (int i = 0; i < argcount; i++)
	{
		GeomToken p(*(++it),false);
		Vector2f v(p.vec.x*scale,p.vec.y*scale);
		v = matrix.multiply2D(v);
		asAtom d1 = asAtomHandler::fromNumber(v.x);
		(*currentpath)->data->append(d1);
		asAtom d2 = asAtomHandler::fromNumber(v.y);
		(*currentpath)->data->append(d2);
	}
	return it;
}
void TokenContainer::fillGraphicsData(Vector* v, _NR<tokenListRef> filltokens, _NR<tokenListRef> stroketokens, int startx, int starty)
{
	ASWorker* wrk = owner->getInstanceWorker();
	MATRIX m;
	// TODO it seems that contrary to specs the coordinates are _not_ in relation to stage
	m.translate(owner->tx+startx*this->scaling,owner->ty+starty*this->scaling);	

	GraphicsPath* currentpath=nullptr;
	bool infill=false;
	if (filltokens)
	{
		for (auto it = filltokens->tokens.cbegin(); it != filltokens->tokens.cend(); it++)
		{
			GeomToken t(*it,false); 
			switch (t.type)
			{
				case SET_STROKE:
					LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for Token type:"<<t.type<<" "<<this->owner->toDebugString());
					it++;
					break;
				case STRAIGHT:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::LINE_TO,1,it,&currentpath,wrk,m,this->scaling);
					break;
				case MOVE:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::MOVE_TO,1,it,&currentpath,wrk,m,this->scaling);
					break;
				case CURVE_QUADRATIC:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::CURVE_TO,2,it,&currentpath,wrk,m,this->scaling);
					break;
				case CLEAR_FILL:
					endGraphicsFill(&currentpath,infill,v,wrk);
					break;
				case CLEAR_STROKE:
				case FILL_KEEP_SOURCE:
					LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for Token type:"<<t.type<<" "<<this->owner->toDebugString());
					break;
				case CURVE_CUBIC:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::CUBIC_CURVE_TO,3,it,&currentpath,wrk,m,this->scaling);
					break;
				case FILL_TRANSFORM_TEXTURE:
					LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for Token type:"<<t.type<<" "<<this->owner->toDebugString());
					it+=6;
					break;
				case SET_FILL:
					endGraphicsFill(&currentpath,infill,v,wrk);
					it = beginGraphicsFill(it,wrk,v,infill);
					break;
			}
		}
		endGraphicsFill(&currentpath,infill,v,wrk);
	}
	if (stroketokens)
	{
		for (auto it = stroketokens->tokens.cbegin(); it != stroketokens->tokens.cend(); it++)
		{
			GeomToken t(*it,false); 
			switch (t.type)
			{
				case SET_STROKE:
					LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for Token type:"<<t.type<<" "<<this->owner->toDebugString());
					it++;
					break;
				case STRAIGHT:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::LINE_TO,1,it,&currentpath,wrk,m,this->scaling);
					break;
				case MOVE:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::MOVE_TO,1,it,&currentpath,wrk,m,this->scaling);
					break;
				case CURVE_QUADRATIC:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::CURVE_TO,2,it,&currentpath,wrk,m,this->scaling);
					break;
				case CLEAR_FILL:
					endGraphicsFill(&currentpath,infill,v,wrk);
					break;
				case CLEAR_STROKE:
				case FILL_KEEP_SOURCE:
					LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for Token type:"<<t.type<<" "<<this->owner->toDebugString());
					break;
				case CURVE_CUBIC:
					it = addDrawCommand(GRAPHICSPATH_COMMANDTYPE::CUBIC_CURVE_TO,3,it,&currentpath,wrk,m,this->scaling);
					break;
				case FILL_TRANSFORM_TEXTURE:
					LOG(LOG_NOT_IMPLEMENTED,"fillGraphicsData for Token type:"<<t.type<<" "<<this->owner->toDebugString());
					it+=6;
					break;
				case SET_FILL:
				{
					endGraphicsFill(&currentpath,infill,v,wrk);
					it = beginGraphicsFill(it,wrk,v,infill);
					break;
				}
			}
		}
		endGraphicsFill(&currentpath,infill,v,wrk);
	}
}
