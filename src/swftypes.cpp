/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2008-2013  Alessandro Pignotti (a.pignotti@sssup.it)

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

#define GL_GLEXT_PROTOTYPES

#include "swftypes.h"
#include "scripting/abc.h"
#include "logger.h"
#include <string.h>
#include <stdlib.h>
#include <cmath>
#include <iomanip>
#include <algorithm>

#include "exceptions.h"
#include "compat.h"
#include "backends/geometry.h"
#include "scripting/toplevel/ASString.h"
#include "scripting/flash/display/BitmapData.h"
#include "scripting/flash/display/RootMovieClip.h"
#include "scripting/flash/geom/flashgeom.h"
#include "scripting/flash/system/ApplicationDomain.h"
#include "scripting/toplevel/Array.h"
#include "scripting/toplevel/ASQName.h"
#include "scripting/toplevel/Number.h"
#include "scripting/toplevel/Null.h"
#include "scripting/toplevel/Boolean.h"
#include "scripting/toplevel/Integer.h"
#include "scripting/toplevel/UInteger.h"
#include "scripting/toplevel/Undefined.h"
#include "parsing/tags.h"


using namespace std;
using namespace lightspark;

const tiny_string multiname::qualifiedString(SystemState* sys, bool forDescribeType) const
{
	assert_and_throw(ns.size()>=1);
	assert_and_throw(name_type==NAME_STRING);
	if (forDescribeType && name_s_id == BUILTIN_STRINGS::ANY)
		return "*";
	const tiny_string nsName=sys->getStringFromUniqueId(ns[0].nsNameId);
	const tiny_string name=sys->getStringFromUniqueId(name_s_id);
	if(nsName.empty())
		return name;
	else
	{
		tiny_string ret=nsName;
		ret+= forDescribeType ? "::" : ".";
		if (forDescribeType && nsName=="__AS3__.vec" && name.startsWith("Vector$"))
		{
			tiny_string tmp("Vector.<");
			tmp += name.substr_bytes(7,UINT32_MAX);
			tmp += ">";
			ret+=tmp;
		}
		else
			ret+=name;
		return ret;
	}
}

const tiny_string multiname::normalizedName(ASWorker* wrk) const
{
	switch(name_type)
	{
		case multiname::NAME_INT:
			return Integer::toString(name_i);
		case multiname::NAME_UINT:
			return UInteger::toString(name_ui);
		case multiname::NAME_NUMBER:
			return Number::toString(name_d);
		case multiname::NAME_STRING:
			return wrk->getSystemState()->getStringFromUniqueId(name_s_id);
		case multiname::NAME_OBJECT:
			return asAtomHandler::isValid(name_o) ? asAtomHandler::toString(name_o,wrk) : "*";
		default:
			assert("Unexpected name kind" && false);
			//Should never reach this
			return "";
	}
}

uint32_t multiname::normalizedNameId(ASWorker* wrk) const
{
	switch(name_type)
	{
		case multiname::NAME_STRING:
			return name_s_id;
		case multiname::NAME_INT:
		case multiname::NAME_UINT:
		case multiname::NAME_NUMBER:
		case multiname::NAME_OBJECT:
			if (name_s_id != UINT32_MAX)
				return name_s_id;
			else
				return wrk->getSystemState()->getUniqueStringId(normalizedName(wrk));
		default:
			assert("Unexpected name kind" && false);
			//Should never reach this
			return -1;
	}
}

const tiny_string multiname::normalizedNameUnresolved(SystemState* sys) const
{
	switch(name_type)
	{
		case multiname::NAME_INT:
			return Integer::toString(name_i);
		case multiname::NAME_UINT:
			return UInteger::toString(name_ui);
		case multiname::NAME_NUMBER:
			return Number::toString(name_d);
		case multiname::NAME_STRING:
			return sys->getStringFromUniqueId(name_s_id);
		case multiname::NAME_OBJECT:
			return asAtomHandler::isValid(name_o) ? asAtomHandler::getObjectNoCheck(name_o)->getClassName() : "*";
		default:
			assert("Unexpected name kind" && false);
			//Should never reach this
			return "";
	}
}

void multiname::setName(asAtom& n,ASWorker* w)
{
	if (name_type==NAME_OBJECT) {
		ASATOM_DECREF(name_o);
		name_o = asAtomHandler::invalidAtom;
	}

	switch(asAtomHandler::getObjectType(n))
	{
	case T_INTEGER:
		name_i=asAtomHandler::getInt(n);
		name_type = NAME_INT;
		name_s_id = UINT32_MAX;
		isInteger=true;
		break;
	case T_UINTEGER:
		name_ui=asAtomHandler::getUInt(n);
		name_type = NAME_UINT;
		name_s_id = UINT32_MAX;
		isInteger=true;
		break;
	case T_NUMBER:
		name_d=asAtomHandler::toNumber(n);
		name_type = NAME_NUMBER;
		name_s_id = UINT32_MAX;
		isInteger=false;
		break;
	case T_BOOLEAN:
		name_o=n;
		name_type = NAME_OBJECT;
		name_s_id = UINT32_MAX;
		isInteger=false;
		break;
	case T_QNAME:
		{
			ASQName* qname=asAtomHandler::as<ASQName>(n);
			name_s_id=qname->local_name;
			name_type = NAME_STRING;
			isInteger=Array::isIntegerWithoutLeadingZeros(w->getSystemState()->getStringFromUniqueId(name_s_id));
		}
		break;
	case T_STRING:
		{
			name_s_id=asAtomHandler::toStringId(n,w);
			name_type = NAME_STRING;
			isInteger=Array::isIntegerWithoutLeadingZeros(w->getSystemState()->getStringFromUniqueId(name_s_id));
		}
		break;
	case T_NULL:
		name_o=asAtomHandler::nullAtom;
		name_type = NAME_OBJECT;
		name_s_id = UINT32_MAX;
		isInteger=false;
		break;
	case T_UNDEFINED:
		name_o=asAtomHandler::undefinedAtom;
		name_type = NAME_OBJECT;
		name_s_id = UINT32_MAX;
		isInteger=false;
		break;
	default:
		ASATOM_INCREF(n);
		name_o=n;
		name_type = NAME_OBJECT;
		name_s_id = UINT32_MAX;
		isInteger=false;
		break;
	}
}

void multiname::resetNameIfObject()
{
	if(name_type==NAME_OBJECT)
	{
		ASATOM_DECREF(name_o);
		name_o = asAtomHandler::invalidAtom;
	}
}

bool multiname::toUInt(ASWorker* wrk, uint32_t& index, bool acceptStringFractions, bool *isNumber, bool forAVM1) const
{
	if (isNumber)
		*isNumber = false;
	switch(name_type)
	{
		//We try to convert this to an index, otherwise bail out
		case multiname::NAME_STRING:
		case multiname::NAME_OBJECT:
		{
			tiny_string str;
			if(name_type==multiname::NAME_STRING)
			{
				if (name_s_id < BUILTIN_STRINGS::LAST_BUILTIN_STRING &&
					((name_s_id < 0x30) || (name_s_id > 0x39))) // char 0-9
					return false;
				str=wrk->getSystemState()->getStringFromUniqueId(name_s_id);
			}
			else
				str=asAtomHandler::toString(name_o,wrk);

			if(str.empty())
				return false;
			index=0;
			uint64_t parsed = 0;
			bool isnegative=false;
			for(auto i=str.begin(); i!=str.end(); ++i)
			{
				if (*i == '-')
				{
					isnegative=true;
					continue;
				}
				if (*i == '.' && acceptStringFractions)
				{
					if (i==str.begin())
						return false;
					
					// Accept fractional part if it
					// is all zeros, e.g. "2.00"
					++i;
					for (; i!=str.end(); ++i)
						if (*i != '0')
						{
							if (isNumber)
								*isNumber = true;
							return false;
						}
					break;
				}
				else if(!i.isdigit())
					return false;
				parsed*=10;
				parsed+=i.digit_value();
				if (parsed > UINT32_MAX && !forAVM1)
					break;
			}
			if (isNumber)
				*isNumber = true;
			if (parsed > UINT32_MAX && !forAVM1)
				return false;

			index = (uint32_t)parsed;
			if (isnegative)
				return false;
			break;
		}
		//This is already an int, so its good enough
		case multiname::NAME_INT:
			if(name_i < 0)
				return false;
			index=name_i;
			break;
		case multiname::NAME_UINT:
			index=name_ui;
			break;
		case multiname::NAME_NUMBER:
			if (forAVM1)
			{
				if(!Number::isInteger(name_d) || name_d > UINT32_MAX)
					return false;
			}
			else
			{
				if(!Number::isInteger(name_d) || name_d < 0 || name_d > UINT32_MAX)
					return false;
			}
			index=name_d;
			break;
		default:
			// Not reached
			assert(false);
	}

	return true;
}

std::ostream& lightspark::operator<<(std::ostream& s, const QName& r)
{
	s << getSys()->getStringFromUniqueId(r.nsStringId) << ':' << getSys()->getStringFromUniqueId(r.nameId);
	return s;
}

std::ostream& lightspark::operator<<(std::ostream& s, const tiny_string& r)
{
	//s << r.buf would stop at the first '\0'
	s << std::string(r.buf,r.numBytes());
	return s;
}

std::ostream& lightspark::operator<<(std::ostream& s, const nsNameAndKind& r)
{
	const char* prefix;
	switch(r.kind)
	{
		case NAMESPACE:
			prefix="ns:";
			break;
		case PACKAGE_NAMESPACE:
			prefix="pakns:";
			break;
		case PACKAGE_INTERNAL_NAMESPACE:
			prefix="pakintns:";
			break;
		case PROTECTED_NAMESPACE:
			prefix="protns:";
			break;
		case EXPLICIT_NAMESPACE:
			prefix="explns:";
			break;
		case STATIC_PROTECTED_NAMESPACE:
			prefix="staticprotns:";
			break;
		case PRIVATE_NAMESPACE:
			prefix="privns:";
			break;
		default:
			//Not reached
			assert("Unexpected namespace kind" && false);
			prefix="";
			break;
	}
	s << prefix << getSys()->getStringFromUniqueId(r.nsNameId);
	return s;
}

std::ostream& lightspark::operator<<(std::ostream& s, const multiname& r)
{
	for(unsigned int i=0;i<r.ns.size();i++)
	{
		s << '[' << r.ns[i] << "] ";
	}
	if(r.name_type==multiname::NAME_INT)
		s << r.name_i;
	else if(r.name_type==multiname::NAME_UINT)
		s << r.name_ui;
	else if(r.name_type==multiname::NAME_NUMBER)
		s << r.name_d;
	else if(r.name_type==multiname::NAME_STRING)
		s << getSys()->getStringFromUniqueId(r.name_s_id);
	else
		s << asAtomHandler::toDebugString(r.name_o);
	return s;
}

lightspark::RECT::RECT():Xmin(0),Xmax(0),Ymin(0),Ymax(0)
{
}

lightspark::RECT::RECT(int32_t a, int32_t b, int32_t c, int32_t d):Xmin(a),Xmax(b),Ymin(c),Ymax(d)
{
}

bool RECT::operator==(const RECT& r) const
{
	return Xmin==r.Xmin && Xmax==r.Xmax && Ymin==r.Ymin && Ymax==r.Ymax;
}

RECT::operator RectTwips() const
{
	return RectTwips
	(
		Twips::fromPx(Xmin),
		Twips::fromPx(Ymin),
		Twips::fromPx(Xmax),
		Twips::fromPx(Ymax)
	);
}

RECT::operator RectF() const
{
	return RectF(Xmin, Ymin, Xmax, Ymax);
}

std::ostream& lightspark::operator<<(std::ostream& s, const RECT& r)
{
	s << '{' << (int)r.Xmin << ',' << r.Xmax << ',' << r.Ymin << ',' << r.Ymax << '}';
	return s;
}

ostream& lightspark::operator<<(ostream& s, const STRING& t)
{
	for(unsigned int i=0;i<t.String.size();i++)
		s << t.String[i];
	return s;
}

std::ostream& lightspark::operator<<(std::ostream& s, const RGBA& r)
{
	s << "RGBA <" << (int)r.Red << ',' << (int)r.Green << ',' << (int)r.Blue << ',' << (int)r.Alpha << '>';
	return s;
}

std::ostream& lightspark::operator<<(std::ostream& s, const RGB& r)
{
	s << "RGB <" << (int)r.Red << ',' << (int)r.Green << ',' << (int)r.Blue << '>';
	return s;
}

MATRIX::MATRIX(number_t sx, number_t sy, number_t sk0, number_t sk1, number_t tx, number_t ty)
{
	xx=sx;
	yy=sy;
	yx=sk0;
	xy=sk1;
	x0=tx;
	y0=ty;
}

MATRIX MATRIX::getInverted() const
{
	MATRIX ret(*this);
	number_t det = ret.xx * ret.yy - ret.yx * ret.xy;
	if (abs(det) > std::numeric_limits<number_t>::epsilon())
	{
		ret.xx = yy / det;
		ret.yx = yx / -det;
		ret.xy = xy / -det;
		ret.yy = xx / det;
		ret.x0 = (yy * x0 - xy * y0) / -det;
		ret.y0 = (yx * x0 - xx * y0) / det;
	}
	else
	{
		//Flash does not fail for non invertible matrices
		//but the result contains a few NaN and Infinite.
		//Just fill the result with NaN
		ret.xx=numeric_limits<double>::quiet_NaN();
		ret.yx=numeric_limits<double>::quiet_NaN();
		ret.xy=numeric_limits<double>::quiet_NaN();
		ret.yy=numeric_limits<double>::quiet_NaN();
		ret.x0=numeric_limits<double>::quiet_NaN();
		ret.y0=numeric_limits<double>::quiet_NaN();
	}
	return ret;
}

bool MATRIX::isInvertible() const
{
	const number_t den=xx*yy-yx*xy;
	return (fabs(den) > 1e-6);
}

// algorithm for scale and rotation getters taken from https://math.stackexchange.com/questions/13150/extracting-rotation-scale-values-from-2d-transformation-matrix
// this handles negative scales properly
number_t MATRIX::getScaleX() const
{
	number_t ret = 0;
	if (xx != 0 || yx != 0)
		ret = sqrt(xx * xx + yx * yx);
	else if (xy != 0 || yy != 0)
		ret = (xx * yy - yx * xy) / sqrt(xy * xy + yy * yy);
	return ret;
}

number_t MATRIX::getScaleY() const
{
	number_t ret = 0;
	if (xx != 0 || yx != 0)
		ret = (xx * yy - yx * xy) / sqrt(xx * xx + yx * yx);
	else if (xy != 0 || yy != 0)
		ret = sqrt(xy * xy + yy * yy);
	return ret;
}

number_t MATRIX::getRotation() const
{
	number_t ret = 0;
	if (xx != 0 || yx != 0)
	{
		ret = sqrt(xx * xx + yx * yx);
		ret = yx > 0 ? acos(xx / ret) : -acos(xx / ret);
	}
	else if (xy != 0 || yy != 0)
	{
		ret = sqrt(xy * xy + yy * yy);
		ret = M_PI / 2.0 - (yy > 0 ? acos(-xy / ret) : -acos(xy / ret));
	}
	return ret*180.0/M_PI;
}

void MATRIX::rotate(number_t angle)
{
	number_t s = sin (angle);
	number_t c = cos (angle);
	MATRIX m(c,c,s,-s,0,0);
	*this = m.multiplyMatrix(*this);
}

void MATRIX::scale(number_t sx, number_t sy)
{
	MATRIX m(sx,sy,0,0,0,0);
	*this = m.multiplyMatrix(*this);
}

void MATRIX::translate(number_t dx, number_t dy)
{
	MATRIX m(1,1,0,0,dx,dy);
	*this = m.multiplyMatrix(*this);
}

void MATRIX::get4DMatrix(float matrix[16]) const
{
	memset(matrix,0,sizeof(float)*16);
	matrix[0]=xx;
	matrix[1]=yx;

	matrix[4]=xy;
	matrix[5]=yy;

	matrix[10]=1;

	matrix[12]=x0;
	matrix[13]=y0;
	matrix[15]=1;
}

Vector2f MATRIX::multiply2D(const Vector2f& in) const
{
	Vector2f out;
	multiply2D(in.x,in.y,out.x,out.y);
	return out;
}

Vector2Twips MATRIX::multiply2D(const Vector2Twips& in) const
{
	number_t x;
	number_t y;
	multiply2D(in.x, in.y, x, y);
	return Vector2Twips(x, y);
}

Vector2 MATRIX::multiply2D(const Vector2& in) const
{
	number_t xout;
	number_t yout;
	multiply2D(in.x,in.y,xout,yout);
	return Vector2(xout,yout);
}

void MATRIX::multiply2D(number_t xin, number_t yin, number_t& xout, number_t& yout) const
{
	xout = xx * xin + xy * yin + x0 ;
	yout = yx * xin + yy * yin + y0;
}

MATRIX MATRIX::multiplyMatrix(const MATRIX& r) const
{
	MATRIX ret;
	//Do post multiplication
	ret.xx = r.xx * xx + r.yx * xy;
	ret.yx = r.xx * yx + r.yx * yy;

	ret.xy = r.xy * xx + r.yy * xy;
	ret.yy = r.xy * yx + r.yy * yy;

	ret.x0 = r.x0 * xx + r.y0 * xy + x0;
	ret.y0 = r.x0 * yx + r.y0 * yy + y0;
	return ret;
}

bool MATRIX::operator!=(const MATRIX& r) const
{
	return xx!=r.xx || yx!=r.yx || xy!=r.xy || yy!=r.yy ||
		x0!=r.x0 || y0!=r.y0;
}
bool MATRIX::operator==(const MATRIX& r) const
{
	return xx==r.xx && yx==r.yx && xy==r.xy && yy==r.yy &&
		x0==r.x0 && y0==r.y0;
}

std::ostream& lightspark::operator<<(std::ostream& s, const MATRIX& r)
{
	s << "| " << r.xx << ' ' << r.yx << " |" << std::endl;
	s << "| " << r.xy << ' ' << r.yy << " |" << std::endl;
	s << "| " << r.x0 << ' ' << r.y0 << " |" << std::endl;
	return s;
}

std::istream& lightspark::operator>>(std::istream& stream, STRING& v)
{
	v.String.clear();
	UI8 c;
	do
	{
		stream >> c;
		if(c==0)
			break;
		v.String.push_back(c);
	}
	while(c!=0);
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, RECT& v)
{
	BitStream s(stream);
	int nbits=UB(5,s);
	v.Xmin=SB(nbits,s);
	v.Xmax=SB(nbits,s);
	v.Ymin=SB(nbits,s);
	v.Ymax=SB(nbits,s);
	return stream;
}

std::istream& lightspark::operator>>(std::istream& s, RGB& v)
{
	s >> v.Red >> v.Green >> v.Blue;
	return s;
}

std::istream& lightspark::operator>>(std::istream& s, RGBA& v)
{
	s >> v.Red >> v.Green >> v.Blue >> v.Alpha;
	return s;
}

void LINESTYLEARRAY::appendStyles(const LINESTYLEARRAY& r)
{
	assert(version!=0xff);

	assert_and_throw(r.version==version);
	if(version<4)
		LineStyles.insert(LineStyles.end(),r.LineStyles.begin(),r.LineStyles.end());
	LineStyles2.insert(LineStyles2.end(),r.LineStyles2.begin(),r.LineStyles2.end());
}

std::istream& lightspark::operator>>(std::istream& s, LINESTYLEARRAY& v)
{
	assert(v.version!=0xff);
	UI8 LineStyleCount;
	s >> LineStyleCount;
	if(LineStyleCount==0xff)
		LOG(LOG_ERROR,"Line array extended not supported");
	if(v.version<4)
	{
		for(int i=0;i<LineStyleCount;i++)
		{
			LINESTYLE tmp(v.version);
			s >> tmp;
			v.LineStyles.push_back(tmp);
			LINESTYLE2 tmp2(v.version);
			tmp2.Color = tmp.Color;
			tmp2.Width = tmp.Width;
			v.LineStyles2.push_back(tmp2);
		}
	}
	else
	{
		for(int i=0;i<LineStyleCount;i++)
		{
			LINESTYLE2 tmp(v.version);
			s >> tmp;
			v.LineStyles2.push_back(tmp);
		}
	}
	return s;
}

std::istream& lightspark::operator>>(std::istream& s, MORPHLINESTYLEARRAY& v)
{
	UI8 LineStyleCount;
	s >> LineStyleCount;
	if(LineStyleCount==0xff)
		LOG(LOG_ERROR,"Line array extended not supported");
	assert(v.version==1 || v.version==2);
	if(v.version==1)
	{
		for(int i=0;i<LineStyleCount;i++)
		{
			MORPHLINESTYLE t;
			s >> t;
			v.LineStyles.emplace_back(t);
			MORPHLINESTYLE2 tmp2;
			tmp2.StartCapStyle=0;
			tmp2.JoinStyle=0;
			tmp2.HasFillFlag=false;
			tmp2.NoHScaleFlag=false;
			tmp2.NoVScaleFlag=false;
			tmp2.PixelHintingFlag=false;
			tmp2.NoClose=false;
			tmp2.EndCapStyle=0;
			tmp2.StartWidth = t.StartWidth;
			tmp2.EndWidth = t.EndWidth;
			tmp2.StartColor = t.StartColor;
			tmp2.EndColor = t.EndColor;
			v.LineStyles2.push_back(tmp2);
		}
	}
	else
	{
		for(int i=0;i<LineStyleCount;i++)
		{
			MORPHLINESTYLE2 t;
			s >> t;
			v.LineStyles2.emplace_back(t);
		}
	}
	return s;
}

void FILLSTYLEARRAY::appendStyles(const FILLSTYLEARRAY& r)
{
	assert(version!=0xff);

	FillStyles.insert(FillStyles.end(),r.FillStyles.begin(),r.FillStyles.end());
}

std::istream& lightspark::operator>>(std::istream& s, FILLSTYLEARRAY& v)
{
	assert(v.version!=0xff);
	UI8 FillStyleCount;
	s >> FillStyleCount;
	int fsc = FillStyleCount;
	if(FillStyleCount==0xff)
	{
		UI16_SWF ExtendedFillStyleCount;
		s >> ExtendedFillStyleCount;
		fsc = ExtendedFillStyleCount;
	}
	for(int i=0;i<fsc;i++)
	{
		FILLSTYLE t(v.version);
		s >> t;
		v.FillStyles.push_back(t);
	}
	return s;
}

std::istream& lightspark::operator>>(std::istream& s, MORPHFILLSTYLEARRAY& v)
{
	UI8 FillStyleCount;
	s >> FillStyleCount;
	if(FillStyleCount==0xff)
		LOG(LOG_ERROR,"Fill array extended not supported");
	for(int i=0;i<FillStyleCount;i++)
	{
		MORPHFILLSTYLE t;
		s >> t;
		v.FillStyles.emplace_back(t);
	}
	return s;
}

std::istream& lightspark::operator>>(std::istream& s, SHAPE& v)
{
	BitStream bs(s);
	v.NumFillBits=UB(4,bs);
	v.NumLineBits=UB(4,bs);
	// this is not mentioned in the specs, but it seems if NumFillBits and NumLineBits are 0 in font tags, no shaperecords are read.
	if (v.forfont && v.NumFillBits == 0 && v.NumLineBits==0)
		return s;
	do
	{
		v.ShapeRecords.push_back(SHAPERECORD(&v,bs));
	}
	while(v.ShapeRecords.back().TypeFlag || v.ShapeRecords.back().StateNewStyles || v.ShapeRecords.back().StateLineStyle || 
			v.ShapeRecords.back().StateFillStyle1 || v.ShapeRecords.back().StateFillStyle0 || 
			v.ShapeRecords.back().StateMoveTo);
	return s;
}

std::istream& lightspark::operator>>(std::istream& s, SHAPEWITHSTYLE& v)
{
	v.FillStyles.version=v.version;
	v.LineStyles.version=v.version;
	s >> v.FillStyles >> v.LineStyles;
	BitStream bs(s);
	v.NumFillBits=UB(4,bs);
	v.NumLineBits=UB(4,bs);
	do
	{
		v.ShapeRecords.push_back(SHAPERECORD(&v,bs));
	}
	while(v.ShapeRecords.back().TypeFlag || v.ShapeRecords.back().StateNewStyles || v.ShapeRecords.back().StateLineStyle || 
			v.ShapeRecords.back().StateFillStyle1 || v.ShapeRecords.back().StateFillStyle0 || 
			v.ShapeRecords.back().StateMoveTo);
	return s;
}

istream& lightspark::operator>>(istream& s, LINESTYLE2& v)
{
	s >> v.Width;
	BitStream bs(s);
	v.StartCapStyle=UB(2,bs);
	v.JointStyle=UB(2,bs);
	v.HasFillFlag=UB(1,bs);
	v.NoHScaleFlag=UB(1,bs);
	v.NoVScaleFlag=UB(1,bs);
	v.PixelHintingFlag=UB(1,bs);
	bs.discard(5);
	v.NoClose=UB(1,bs);
	v.EndCapStyle=UB(2,bs);
	if(v.JointStyle==2)
		s >> v.MiterLimitFactor;
	if(v.HasFillFlag)
		s >> v.FillType;
	else
		s >> v.Color;

	return s;
}

istream& lightspark::operator>>(istream& s, LINESTYLE& v)
{
	s >> v.Width;
	if(v.version==2 || v.version==1)
	{
		RGB tmp;
		s >> tmp;
		v.Color=tmp;
	}
	else
		s >> v.Color;
	return s;
}

istream& lightspark::operator>>(istream& s, MORPHLINESTYLE& v)
{
	s >> v.StartWidth >> v.EndWidth >> v.StartColor >> v.EndColor;
	return s;
}

istream& lightspark::operator>>(istream& s, MORPHLINESTYLE2& v)
{
	s >> v.StartWidth >> v.EndWidth;
	BitStream bs(s);
	v.StartCapStyle = UB(2,bs);
	v.JoinStyle = UB(2,bs);
	v.HasFillFlag = UB(1,bs);
	v.NoHScaleFlag = UB(1,bs);
	v.NoVScaleFlag = UB(1,bs);
	v.PixelHintingFlag = UB(1,bs);
	bs.discard(5);
	v.NoClose = UB(1,bs);
	v.EndCapStyle = UB(2,bs);
	if(v.JoinStyle==2)
		s >> v.MiterLimitFactor;
	if(!v.HasFillFlag)
		s >> v.StartColor >> v.EndColor;
	else
		s >> v.FillType;
	return s;
}

std::istream& lightspark::operator>>(std::istream& in, TEXTRECORD& v)
{
	BitStream bs(in);
	bool TextRecordType=UB(1,bs);
	v.empty=!TextRecordType;
	UB StyleFlagsReserved=UB(3,bs);
	if(StyleFlagsReserved)
		LOG(LOG_ERROR,"Reserved bits not so reserved");
	bool StyleFlagsHasFont=UB(1,bs);
	v.StyleFlagsHasColor=UB(1,bs);
	v.StyleFlagsHasYOffset=UB(1,bs);
	v.StyleFlagsHasXOffset=UB(1,bs);
	if(!TextRecordType)
		return in;
	if(StyleFlagsHasFont)
		in >> v.FontID;
	else
		v.FontID=0;
	if(v.StyleFlagsHasColor)
	{
		if(v.parent->version==1)
		{
			RGB t;
			in >> t;
			v.TextColor=t;
		}
		else if(v.parent->version==2)
		{
			RGBA t;
			in >> t;
			v.TextColor=t;
		}
		else
			assert(false);
	}
	if(v.StyleFlagsHasXOffset)
		in >> v.XOffset;
	if(v.StyleFlagsHasYOffset)
		in >> v.YOffset;
	if(StyleFlagsHasFont)
		in >> v.TextHeight;
	UI8 GlyphCount;
	in >> GlyphCount;
	v.GlyphEntries.clear();
	for(int i=0;i<GlyphCount;i++)
	{
		v.GlyphEntries.push_back(GLYPHENTRY(&v,bs));
	}
	return in;
}

std::istream& lightspark::operator>>(std::istream& s, GRADRECORD& v)
{
	s >> v.Ratio;
	if(v.version==1 || v.version==2)
	{
		RGB tmp;
		s >> tmp;
		v.Color=tmp;
	}
	else
		s >> v.Color;

	return s;
}

std::istream& lightspark::operator>>(std::istream& s, GRADIENT& v)
{
	BitStream bs(s);
	v.SpreadMode=UB(2,bs);
	v.InterpolationMode=UB(2,bs);
	int NumGradient=UB(4,bs);
	GRADRECORD gr(v.version);
	for(int i=0;i<NumGradient;i++)
	{
		s >> gr;
		v.GradientRecords.push_back(gr);
	}
	sort(v.GradientRecords.begin(),v.GradientRecords.end());
	if (v.isFocal)
		s >> v.FocalPoint;
	return s;
}

inline RGBA medianColor(const RGBA& a, const RGBA& b, float factor)
{
	return RGBA(a.Red+(b.Red-a.Red)*factor,
		a.Green+(b.Green-a.Green)*factor,
		a.Blue+(b.Blue-a.Blue)*factor,
		a.Alpha+(b.Alpha-a.Alpha)*factor);
}

std::istream& lightspark::operator>>(std::istream& s, FILLSTYLE& v)
{
	UI8 tmp;
	s >> tmp;
	v.FillStyleType=(FILL_STYLE_TYPE)(int)tmp;
	if(v.FillStyleType==SOLID_FILL)
	{
		if(v.version==1 || v.version==2)
		{
			RGB tmp;
			s >> tmp;
			v.Color=tmp;
		}
		else
			s >> v.Color;
	}
	else if(v.FillStyleType==LINEAR_GRADIENT || v.FillStyleType==RADIAL_GRADIENT || v.FillStyleType==FOCAL_RADIAL_GRADIENT)
	{
		s >> v.Matrix;
		v.Gradient.version=v.version;
		v.Gradient.isFocal=v.FillStyleType==FOCAL_RADIAL_GRADIENT;
		s >> v.Gradient;
		v.bitmap = _MNR(new BitmapContainer(nullptr)); // for caching the nanoVG gradient
	}
	else if(v.FillStyleType==REPEATING_BITMAP || v.FillStyleType==CLIPPED_BITMAP || v.FillStyleType==NON_SMOOTHED_REPEATING_BITMAP || 
			v.FillStyleType==NON_SMOOTHED_CLIPPED_BITMAP)
	{
		UI16_SWF bitmapId;
		s >> bitmapId >> v.Matrix;
		//Lookup the bitmap in the dictionary
		if(bitmapId!=65535)
		{
			try
			{
				const DictionaryTag* dict=getParseThread()->getApplicationDomain()->dictionaryLookup(bitmapId);
				const BitmapTag* b = dynamic_cast<const BitmapTag*>(dict);
				if(!b)
				{
					LOG(LOG_ERROR,"Invalid bitmap ID " << bitmapId);
					v.bitmap.reset();
					//throw ParseException("Invalid ID for bitmap");
				}
				else
					v.bitmap = b->getBitmap();
			}
			catch(RunTimeException& e)
			{
				//Thrown if the bitmapId does not exists in dictionary
				LOG(LOG_ERROR,"Exception in FillStyle parsing: " << e.what());
				v.bitmap.reset();
			}
		}
		else
		{
			//The bitmap might be invalid, the style should not be used
			v.bitmap.reset();
		}
	}
	else
	{
		LOG(LOG_ERROR,"Not supported fill style " << (int)v.FillStyleType);
	throw ParseException("Not supported fill style");
	}
	return s;
}


std::istream& lightspark::operator>>(std::istream& s, MORPHFILLSTYLE& v)
{
	UI8 tmp;
	s >> tmp;
	v.FillStyleType=(FILL_STYLE_TYPE)(int)tmp;
	if(v.FillStyleType==SOLID_FILL)
	{
		s >> v.StartColor >> v.EndColor;
	}
	else if(v.FillStyleType==LINEAR_GRADIENT || v.FillStyleType==RADIAL_GRADIENT || v.FillStyleType==FOCAL_RADIAL_GRADIENT)
	{
		s >> v.StartGradientMatrix >> v.EndGradientMatrix;
		BitStream bs(s);
		v.SpreadMode = UB(2,bs);
		v.InterpolationMode = UB(2,bs);
		int NumGradients = UB(4,bs);
		UI8 t;
		RGBA t2;
		for(int i=0;i<NumGradients;i++)
		{
			s >> t >> t2;
			v.StartRatios.push_back(t);
			v.StartColors.push_back(t2);
			s >> t >> t2;
			v.EndRatios.push_back(t);
			v.EndColors.push_back(t2);
		}
		if (v.FillStyleType==FOCAL_RADIAL_GRADIENT)
			s >> v.StartFocalPoint >> v.EndFocalPoint;
	}
	else if(v.FillStyleType==REPEATING_BITMAP
		|| v.FillStyleType==CLIPPED_BITMAP
		|| v.FillStyleType==NON_SMOOTHED_REPEATING_BITMAP
		|| v.FillStyleType==NON_SMOOTHED_CLIPPED_BITMAP)
	{
		UI16_SWF bitmapId;
		s >> bitmapId >> v.StartBitmapMatrix >> v.EndBitmapMatrix;
	}
	else
	{
		LOG(LOG_ERROR,"Not supported fill style 0x" << hex << (int)v.FillStyleType << " at "<< s.tellg()<< dec <<  "... Aborting");
	}
	return s;
}

GLYPHENTRY::GLYPHENTRY(TEXTRECORD* p,BitStream& bs)
{
	GlyphIndex = UB(p->parent->GlyphBits,bs);
	GlyphAdvance = SB(p->parent->AdvanceBits,bs);
}

SHAPERECORD::SHAPERECORD(SHAPE* parent,BitStream& bs):AnchorDeltaX(0),AnchorDeltaY(0),DeltaX(0),DeltaY(0),
	TypeFlag(false),StateNewStyles(false),StateLineStyle(false),StateFillStyle1(false),StateFillStyle0(false),StateMoveTo(false),StraightFlag(false)
{
	TypeFlag = UB(1,bs);
	if(TypeFlag)
	{
		StraightFlag=UB(1,bs);
		uint32_t NumBits=UB(4,bs);
		if(StraightFlag)
		{

			bool GeneralLineFlag=UB(1,bs);
			bool VertLineFlag=false;
			if(!GeneralLineFlag)
				VertLineFlag=UB(1,bs);

			if(GeneralLineFlag || !VertLineFlag)
			{
				DeltaX=SB(NumBits+2,bs);
			}
			if(GeneralLineFlag || VertLineFlag)
			{
				DeltaY=SB(NumBits+2,bs);
			}
		}
		else
		{
			
			DeltaX=SB(NumBits+2,bs);
			DeltaY=SB(NumBits+2,bs);
			AnchorDeltaX=SB(NumBits+2,bs);
			AnchorDeltaY=SB(NumBits+2,bs);
		}
	}
	else
	{
		StateNewStyles = UB(1,bs);
		StateLineStyle = UB(1,bs);
		StateFillStyle1 = UB(1,bs);
		StateFillStyle0 = UB(1,bs);
		StateMoveTo = UB(1,bs);
		if(StateMoveTo)
		{
			uint32_t MoveBits = UB(5,bs);
			DeltaX = SB(MoveBits,bs);
			DeltaY = SB(MoveBits,bs);
		}
		if(StateFillStyle0)
		{
			FillStyle0=UB(parent->NumFillBits,bs);
		}
		if(StateFillStyle1)
		{
			FillStyle1=UB(parent->NumFillBits,bs);
		}
		if(StateLineStyle)
		{
			LineStyle=UB(parent->NumLineBits,bs);
		}
		// contrary to spec StateNewStyles is also allowed in DefineShapeTag
		if(StateNewStyles)// && parent->version >= 2)
		{
			SHAPEWITHSTYLE* ps=dynamic_cast<SHAPEWITHSTYLE*>(parent);
			if(ps==nullptr)
				throw ParseException("Malformed SWF file");
			bs.pos=0;
			FILLSTYLEARRAY a(ps->FillStyles.version);
			bs.f >> a;
			if (!a.FillStyles.empty())
			{
				parent->fillOffset=ps->FillStyles.FillStyles.size();
				ps->FillStyles.appendStyles(a);
			}

			LINESTYLEARRAY b(ps->LineStyles.version);
			bs.f >> b;
			if (!b.LineStyles2.empty())
			{
				parent->lineOffset=ps->LineStyles.LineStyles2.size();
				ps->LineStyles.appendStyles(b);
			}
			parent->NumFillBits=UB(4,bs);
			parent->NumLineBits=UB(4,bs);
		}
		if(StateFillStyle0 && (FillStyle0 != 0))
			FillStyle0+=parent->fillOffset;
		if(StateFillStyle1 && (FillStyle1 != 0))
			FillStyle1+=parent->fillOffset;
		if(StateLineStyle && (LineStyle != 0))
			LineStyle+=parent->lineOffset;
	}
}

void CXFORMWITHALPHA::getParameters(FIXED8& redMultiplier,
									FIXED8& greenMultiplier,
									FIXED8& blueMultiplier,
									FIXED8& alphaMultiplier,
									int16_t& redOffset,
									int16_t& greenOffset,
									int16_t& blueOffset,
									int16_t& alphaOffset) const
{
	// multipliers are stored as values from 0.0 to 1.0
	redMultiplier = RedMultTerm/256.0;
	greenMultiplier = GreenMultTerm/256.0;
	blueMultiplier = BlueMultTerm/256.0;
	alphaMultiplier = AlphaMultTerm/256.0;

	redOffset = RedAddTerm;
	greenOffset = GreenAddTerm;
	blueOffset = BlueAddTerm;
	alphaOffset = AlphaAddTerm;
}
void CXFORMWITHALPHA::getParameters(number_t& redMultiplier,
									number_t& greenMultiplier,
									number_t& blueMultiplier,
									number_t& alphaMultiplier,
									number_t& redOffset,
									number_t& greenOffset,
									number_t& blueOffset,
									number_t& alphaOffset) const
{
	// multipliers are stored as values from 0.0 to 1.0
	redMultiplier = RedMultTerm/256.0;
	greenMultiplier = GreenMultTerm/256.0;
	blueMultiplier = BlueMultTerm/256.0;
	alphaMultiplier = AlphaMultTerm/256.0;

	redOffset = RedAddTerm;
	greenOffset = GreenAddTerm;
	blueOffset = BlueAddTerm;
	alphaOffset = AlphaAddTerm;
}

float CXFORMWITHALPHA::transformedAlpha(float alpha) const
{
	float ret = alpha;
	ret = alpha*AlphaMultTerm/256.;
	ret = alpha + AlphaAddTerm/256.;
	return dmin(dmax(ret, 0.), 1.);
}

bool CXFORMWITHALPHA::isIdentity() const
{
	return (RedMultTerm==256 &&
			GreenMultTerm==256 &&
			BlueMultTerm==256 &&
			AlphaMultTerm==256 &&
			RedAddTerm==0 &&
			GreenAddTerm==0 &&
			BlueAddTerm==0 &&
			AlphaAddTerm==0);
}

std::istream& lightspark::operator>>(std::istream& stream, CXFORMWITHALPHA& v)
{
	BitStream bs(stream);
	bool HasAddTerms=UB(1,bs);
	bool HasMultTerms=UB(1,bs);
	uint8_t NBits=UB(4,bs);
	if(HasMultTerms)
	{
		v.RedMultTerm=SB(NBits,bs);
		v.GreenMultTerm=SB(NBits,bs);
		v.BlueMultTerm=SB(NBits,bs);
		v.AlphaMultTerm=SB(NBits,bs);
	}
	else
	{
		v.RedMultTerm = 256;
		v.GreenMultTerm = 256;
		v.BlueMultTerm = 256;
		v.AlphaMultTerm = 256;
	}
	if(HasAddTerms)
	{
		v.RedAddTerm=SB(NBits,bs);
		v.GreenAddTerm=SB(NBits,bs);
		v.BlueAddTerm=SB(NBits,bs);
		v.AlphaAddTerm=SB(NBits,bs);
	}
	else
	{
		v.RedAddTerm=0;
		v.GreenAddTerm=0;
		v.BlueAddTerm=0;
		v.AlphaAddTerm=0;
	}
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, CXFORM& v)
{
	BitStream bs(stream);
	bool HasAddTerms=UB(1,bs);
	bool HasMultTerms=UB(1,bs);
	uint8_t NBits=UB(4,bs);
	if(HasMultTerms)
	{
		v.RedMultTerm=SB(NBits,bs);
		v.GreenMultTerm=SB(NBits,bs);
		v.BlueMultTerm=SB(NBits,bs);
		v.AlphaMultTerm=256;
	}
	else
	{
		v.RedMultTerm = 256;
		v.GreenMultTerm = 256;
		v.BlueMultTerm = 256;
		v.AlphaMultTerm = 256;
	}
	if(HasAddTerms)
	{
		v.RedAddTerm=SB(NBits,bs);
		v.GreenAddTerm=SB(NBits,bs);
		v.BlueAddTerm=SB(NBits,bs);
		v.AlphaAddTerm=0;
	}
	else
	{
		v.RedAddTerm=0;
		v.GreenAddTerm=0;
		v.BlueAddTerm=0;
		v.AlphaAddTerm=0;
	}
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, MATRIX& v)
{
	BitStream bs(stream);
	int HasScale=UB(1,bs);
	if(HasScale)
	{
		int NScaleBits=UB(5,bs);
		v.xx=FB(NScaleBits,bs);
		v.yy=FB(NScaleBits,bs);
	}
	else
	{
		v.xx = 1;
		v.yy = 1;
	}
	int HasRotate=UB(1,bs);
	if(HasRotate)
	{
		int NRotateBits=UB(5,bs);
		v.yx=FB(NRotateBits,bs);
		v.xy=FB(NRotateBits,bs);
	}
	else
	{
		v.yx = 0;
		v.xy = 0;
	}
	int NTranslateBits=UB(5,bs);
	v.x0=SB(NTranslateBits,bs);
	v.y0=SB(NTranslateBits,bs);
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, BUTTONRECORD& v)
{
	BitStream bs(stream);

	bs.discard(2);
	v.ButtonHasBlendMode=UB(1,bs);
	v.ButtonHasFilterList=UB(1,bs);
	v.ButtonStateHitTest=UB(1,bs);
	v.ButtonStateDown=UB(1,bs);
	v.ButtonStateOver=UB(1,bs);
	v.ButtonStateUp=UB(1,bs);

	if(v.isNull())
		return stream;

	stream >> v.CharacterID >> v.PlaceDepth >> v.PlaceMatrix;

	if (v.buttonVersion==2)
		stream >> v.ColorTransform;

	if(v.ButtonHasFilterList && v.buttonVersion==2)
		stream >> v.FilterList;

	if(v.ButtonHasBlendMode && v.buttonVersion==2)
		stream >> v.BlendMode;
	else
		v.BlendMode = 0;

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, FILTERLIST& v)
{
	
	stream >> v.NumberOfFilters;
	if (v.NumberOfFilters)
	{
		v.Filters = new FILTER[v.NumberOfFilters];
		for(uint8_t i=0;i<v.NumberOfFilters;i++)
			stream >> v.Filters[i];
	}
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, FILTER& v)
{
	stream >> v.FilterID;
	switch(v.FilterID)
	{
		case FILTER::FILTER_DROPSHADOW:
			stream >> v.DropShadowFilter;
			break;
		case FILTER::FILTER_BLUR:
			stream >> v.BlurFilter;
			break;
		case FILTER::FILTER_GLOW:
			stream >> v.GlowFilter;
			break;
		case FILTER::FILTER_BEVEL: 
			stream >> v.BevelFilter;
			break;
		case FILTER::FILTER_GRADIENTGLOW:
			stream >> v.GradientGlowFilter;
			break;
		case FILTER::FILTER_CONVOLUTION:
			stream >> v.ConvolutionFilter;
			break;
		case FILTER::FILTER_COLORMATRIX:
			stream >> v.ColorMatrixFilter;
			break;
		case FILTER::FILTER_GRADIENTBEVEL:
			stream >> v.GradientBevelFilter;
			break;
		default:
			LOG(LOG_ERROR,"Unsupported Filter Id " << (int)v.FilterID<<" "<<stream.tellg());
			throw ParseException("Unsupported Filter Id");
	}
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, GLOWFILTER& v)
{
	stream >> v.GlowColor;
	stream >> v.BlurX;
	stream >> v.BlurY;
	stream >> v.Strength;
	BitStream bs(stream);
	v.InnerGlow = UB(1,bs);
	v.Knockout = UB(1,bs);
	v.CompositeSource = UB(1,bs);
	v.Passes = UB(5,bs);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, DROPSHADOWFILTER& v)
{
	stream >> v.DropShadowColor;
	stream >> v.BlurX;
	stream >> v.BlurY;
	stream >> v.Angle;
	stream >> v.Distance;
	stream >> v.Strength;
	BitStream bs(stream);
	v.InnerShadow = UB(1,bs);
	v.Knockout = UB(1,bs);
	v.CompositeSource = UB(1,bs);
	v.Passes = UB(5,bs);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, BLURFILTER& v)
{
	stream >> v.BlurX;
	stream >> v.BlurY;
	BitStream bs(stream);
	v.Passes = UB(5,bs);
	bs.discard(3);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, BEVELFILTER& v)
{
	// contrary to spec HighlightColor is first entry, then ShadowColor
	stream >> v.HighlightColor; 
	stream >> v.ShadowColor;
	stream >> v.BlurX;
	stream >> v.BlurY;
	stream >> v.Angle;
	stream >> v.Distance;
	stream >> v.Strength;
	BitStream bs(stream);
	v.InnerShadow = UB(1,bs);
	v.Knockout = UB(1,bs);
	v.CompositeSource = UB(1,bs);
	v.OnTop = UB(1,bs);
	v.Passes = UB(4,bs);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, GRADIENTGLOWFILTER& v)
{
	stream >> v.NumColors;
	if (v.NumColors)
	{
		v.GradientColors = new RGBA[v.NumColors];
		v.GradientRatio = new UI8[v.NumColors];
	}
	for(int i = 0; i < v.NumColors; i++)
	{
		stream >> v.GradientColors[i];
	}
	for(int i = 0; i < v.NumColors; i++)
	{
		stream >> v.GradientRatio[i];
	}
	stream >> v.BlurX;
	stream >> v.BlurY;
	stream >> v.Angle;
	stream >> v.Distance;
	stream >> v.Strength;
	BitStream bs(stream);
	v.InnerGlow = UB(1,bs);
	v.Knockout = UB(1,bs);
	v.CompositeSource = UB(1,bs);
	v.OnTop = UB(1,bs);
	v.Passes = UB(4,bs);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, CONVOLUTIONFILTER& v)
{
	stream >> v.MatrixX;
	stream >> v.MatrixY;
	stream >> v.Divisor;
	stream >> v.Bias;
	if (v.MatrixX * v.MatrixY > 0)
	{
		v.Matrix = new FLOAT[v.MatrixX * v.MatrixY];
	}
	for(int i = 0; i < v.MatrixX * v.MatrixY; i++)
	{
		stream >> v.Matrix[i];
	}
	stream >> v.DefaultColor;
	BitStream bs(stream);
	v.Clamp = UB(1,bs);
	v.PreserveAlpha = UB(1,bs);
	bs.discard(6);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, COLORMATRIXFILTER& v)
{
	for (int i = 0; i < 20; i++)
		stream >> v.Matrix[i];

    return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, GRADIENTBEVELFILTER& v)
{
	stream >> v.NumColors;
	if (v.NumColors)
	{
		v.GradientColors = new RGBA[v.NumColors];
		v.GradientRatio = new UI8[v.NumColors];
	}
	for(int i = 0; i < v.NumColors; i++)
	{
		stream >> v.GradientColors[i];
	}
	for(int i = 0; i < v.NumColors; i++)
	{
		stream >> v.GradientRatio[i];
	}
	stream >> v.BlurX;
	stream >> v.BlurY;
	stream >> v.Angle;
	stream >> v.Distance;
	stream >> v.Strength;
	BitStream bs(stream);
	v.InnerShadow = UB(1,bs);
	v.Knockout = UB(1,bs);
	v.CompositeSource = UB(1,bs);
	v.OnTop = UB(1,bs);
	v.Passes = UB(4,bs);

	return stream;
}

std::istream& lightspark::operator>>(std::istream& s, CLIPEVENTFLAGS& v)
{
	BitStream bs(s);
	v.ClipEventKeyUp=UB(1,bs);
	v.ClipEventKeyDown=UB(1,bs);
	v.ClipEventMouseUp=UB(1,bs);
	v.ClipEventMouseDown=UB(1,bs);
	v.ClipEventMouseMove=UB(1,bs);
	v.ClipEventUnload=UB(1,bs);
	v.ClipEventEnterFrame=UB(1,bs);
	v.ClipEventLoad=UB(1,bs);
	v.ClipEventDragOver=UB(1,bs);
	v.ClipEventRollOut=UB(1,bs);
	v.ClipEventRollOver=UB(1,bs);
	v.ClipEventReleaseOutside=UB(1,bs);
	v.ClipEventRelease=UB(1,bs);
	v.ClipEventPress=UB(1,bs);
	v.ClipEventInitialize=UB(1,bs);
	v.ClipEventData=UB(1,bs);
	if (v.getSWFVersion() <= 5)
	{
		v.ClipEventConstruct=false;
		v.ClipEventKeyPress=false;
		v.ClipEventDragOut=false;
	}
	else
	{
		UB(5,bs);
		v.ClipEventConstruct=UB(1,bs);
		v.ClipEventKeyPress=UB(1,bs);
		v.ClipEventDragOut=UB(1,bs);
		UB(8,bs);
	}
	if (v.ClipEventDragOver)
		LOG(LOG_NOT_IMPLEMENTED,"CLIPEVENTFLAG ClipEventDragOver not handled");
	if (v.ClipEventData)
		LOG(LOG_NOT_IMPLEMENTED,"CLIPEVENTFLAG ClipEventData not handled");
	if (v.ClipEventDragOut)
		LOG(LOG_NOT_IMPLEMENTED,"CLIPEVENTFLAG ClipEventDragOut not handled");
	return s;
}

bool CLIPEVENTFLAGS::isNull()
{
	return
			!ClipEventKeyUp &&
			!ClipEventKeyDown &&
			!ClipEventMouseUp &&
			!ClipEventMouseDown &&
			!ClipEventMouseMove &&
			!ClipEventUnload &&
			!ClipEventEnterFrame &&
			!ClipEventLoad &&
			!ClipEventDragOver &&
			!ClipEventRollOut &&
			!ClipEventRollOver &&
			!ClipEventReleaseOutside &&
			!ClipEventRelease &&
			!ClipEventPress &&
			!ClipEventInitialize &&
			!ClipEventData &&
			!ClipEventConstruct &&
			!ClipEventKeyPress &&
			!ClipEventDragOut;
}

std::istream& lightspark::operator>>(std::istream& s, CLIPACTIONRECORD& v)
{
	uint32_t startpos=s.tellg();
	s >> v.EventFlags;
	if(v.EventFlags.isNull())
		return s;
	s >> v.ActionRecordSize;
	uint64_t len = v.ActionRecordSize;
	if (v.EventFlags.ClipEventKeyPress)
	{
		if (len == 0)
			throw ParseException("Malformed SWF file, CLIPACTIONRECORD: ActionRecordSize too small for KeyCode");
		s >> v.KeyCode;
		len -= 1;
	}
	if (v.datatag)
	{
		uint64_t actionpos=uint64_t(v.datatag->numbytes)+v.dataskipbytes+(uint32_t(s.tellg())-startpos);
		if (actionpos > INT32_MAX)
			throw ParseException("Malformed SWF file, CLIPACTIONRECORD: additional data too large");
		v.startactionpos=actionpos;
		v.actions.resize(len+v.startactionpos);
		memcpy(v.actions.data(),v.datatag->bytes,v.datatag->numbytes);
	}
	else
		v.actions.resize(len);
	s.read((char*)(v.actions.data()+v.startactionpos),len);
	return s;
}

bool CLIPACTIONRECORD::isLast()
{
	return EventFlags.isNull();
}

std::istream& lightspark::operator>>(std::istream& s, CLIPACTIONS& v)
{
	uint32_t startpos=s.tellg();
	UI16_SWF Reserved;
	s >> Reserved >> v.AllEventFlags;
	while(1)
	{
		CLIPACTIONRECORD t(v.AllEventFlags.getSWFVersion(),v.dataskipbytes+(uint32_t(s.tellg())-startpos),v.datatag);
		s >> t;
		if(t.isLast())
			break;
		v.ClipActionRecords.push_back(t);
	}
	return s;
}
ASObject* lightspark::abstract_s(ASWorker* wrk)
{
	ASString* ret= Class<ASString>::getInstanceSNoArgs(wrk);
	ret->stringId = BUILTIN_STRINGS::EMPTY;
	ret->hasId = true;
	ret->datafilled=true;
	return ret;
}
ASObject* lightspark::abstract_s(ASWorker* wrk, const char* s, uint32_t len)
{
	ASString* ret= Class<ASString>::getInstanceSNoArgs(wrk);
	ret->data = std::string(s,len);
	ret->stringId = UINT32_MAX;
	ret->hasId = false;
	ret->datafilled=true;
	return ret;
}
ASObject* lightspark::abstract_s(ASWorker* wrk, const char* s, int numbytes, int numchars, bool issinglebyte, bool hasNull,bool isInteger)
{
	ASString* ret= Class<ASString>::getInstanceSNoArgs(wrk);
	ret->data.setValue(s,numbytes,numchars,issinglebyte,hasNull,isInteger,true);
	ret->stringId = UINT32_MAX;
	ret->hasId = false;
	ret->datafilled=true;
	return ret;
}
ASObject* lightspark::abstract_s(ASWorker* wrk, const char* s)
{
	ASString* ret= Class<ASString>::getInstanceSNoArgs(wrk);
	ret->data = s;
	ret->stringId = UINT32_MAX;
	ret->hasId = false;
	ret->datafilled=true;
	return ret;
}
ASObject* lightspark::abstract_s(ASWorker* wrk, const tiny_string& s)
{
	ASString* ret= Class<ASString>::getInstanceSNoArgs(wrk);
	ret->data = s;
	ret->stringId = UINT32_MAX;
	ret->hasId = false;
	ret->datafilled=true;
	return ret;
}
ASObject* lightspark::abstract_s(ASWorker* wrk, uint32_t stringId)
{
	ASString* ret= Class<ASString>::getInstanceSNoArgs(wrk);
	ret->stringId = stringId;
	ret->hasId = true;
	ret->datafilled=false;
	return ret;
}
ASObject* lightspark::abstract_d(ASWorker* wrk, number_t i)
{
	Number* ret=Class<Number>::getInstanceSNoArgs(wrk);
	ret->dval = i;
	ret->isfloat = true;
	return ret;
}
ASObject* lightspark::abstract_d_constant(ASWorker* wrk, number_t i)
{
	Number* ret=new (wrk->getSystemState()->unaccountedMemory) Number(wrk,Class<Number>::getRef(wrk->getSystemState()).getPtr());
	ret->dval = i;
	ret->isfloat = true;
	ret->setRefConstant();
	return ret;
}
ASObject* lightspark::abstract_di(ASWorker* wrk, int64_t i)
{
	Number* ret=Class<Number>::getInstanceSNoArgs(wrk);
	ret->ival = i;
	ret->isfloat = false;
	return ret;
}
ASObject* lightspark::abstract_i(ASWorker* wrk, int32_t i)
{
	Integer* ret=Class<Integer>::getInstanceSNoArgs(wrk);
	ret->val = i;
	return ret;
}

ASObject* lightspark::abstract_ui(ASWorker* wrk, uint32_t i)
{
	UInteger* ret=Class<UInteger>::getInstanceSNoArgs(wrk);
	ret->val = i;
	return ret;
}
ASObject* lightspark::abstract_null(SystemState *sys)
{
	return sys->getNullRef();
}
ASObject* lightspark::abstract_undefined(SystemState *sys)
{
	return sys->getUndefinedRef();
}
ASObject *lightspark::abstract_b(SystemState *sys, bool v)
{
	if(v==true)
		return sys->getTrueRef();
	else
		return sys->getFalseRef();
}

void lightspark::stringToQName(const tiny_string& tmp, tiny_string& name, tiny_string& ns)
{
	//Ok, let's split our string into namespace and name part
	char* collon=tmp.strchr(':');
	if(collon)
	{
		/* collon is not the first character and there is
		 * another collon before it */
		if (collon == tmp.raw_buf() || *(collon+1) != ':')
		{
			name=tmp;
			ns="";
			return;
		}
		uint32_t collon_offset = collon-tmp.raw_buf();
		ns = tmp.substr_bytes(0,collon_offset);
		name = tmp.substr_bytes(collon_offset+2,tmp.numBytes()-collon_offset-2);
		return;
	}
	if (tmp.startsWith("Vector."))
	{
		// name is a Vector template name, add missing ns
		ns="__AS3__.vec";
		name=tmp;
		return;
	}
	else
	{
		// No namespace, look for a package name
		char* dot = tmp.strchrr('.');
		if(dot)
		{
			uint32_t dot_offset = dot-tmp.raw_buf();
			ns = tmp.substr_bytes(0,dot_offset);
			name = tmp.substr_bytes(dot_offset+1,tmp.numBytes()-dot_offset-1);
			return;
		}
	}
	//No namespace or package in the string
	name=tmp;
	ns="";
}

RunState::RunState():last_FP(-1),FP(0),next_FP(0),
	stop_FP(false),explicit_FP(false),inEnterFrame(false),gotoQueued(false),
	creatingframe(false),frameadvanced(false),advancedByTick(false)
{
}

tiny_string QName::getQualifiedName(SystemState *sys,bool fullName) const
{
	tiny_string ret;
	if (nsStringId == BUILTIN_STRINGS::STRING_AS3VECTOR)
	{
		ret = fullName ? "__AS3__.vec::" : "" ;
		tiny_string t = sys->getStringFromUniqueId(nameId);
		uint32_t nsub = t.rfind("$");
		if (nsub != tiny_string::npos)
		{
			uint32_t ns = sys->getUniqueStringId(t.substr_bytes(0,nsub));
			t = t.substr(nsub+1,t.numChars());
			QName qn(sys->getUniqueStringId(t),ns);
			t = qn.getQualifiedName(sys,true);
		}
		if (t=="Vector.<any>")
			t = "Vector.<*>";
		ret += t;
	}
	else if (fullName && nsStringId == BUILTIN_STRINGS::STRING_OBJECT)
		ret = "*";
	else
	{
		if(fullName && nsStringId != BUILTIN_STRINGS::EMPTY)
		{
			ret+=sys->getStringFromUniqueId(nsStringId);
			ret+=fullName ? "::" : ".";
		}
		ret+=sys->getStringFromUniqueId(nameId);
	}
	return ret;
}

QName::operator multiname() const
{
	multiname ret(nullptr);
	ret.name_type = multiname::NAME_STRING;
	ret.name_s_id = nameId;
	ret.ns.emplace_back(getSys(),nsStringId, NAMESPACE);
	ret.isAttribute = false;
	return ret;
}

FILLSTYLE::FILLSTYLE(uint8_t v):Gradient(v,false),FillStyleType(SOLID_FILL),version(v)
{
}

FILLSTYLE::FILLSTYLE(const FILLSTYLE& r):Matrix(r.Matrix),
	Gradient(r.Gradient),bitmap(r.bitmap),ShapeBounds(r.ShapeBounds),Color(r.Color),FillStyleType(r.FillStyleType),version(r.version)
{
}

FILLSTYLE::~FILLSTYLE()
{
}

FILLSTYLE& FILLSTYLE::operator=(const FILLSTYLE& r)
{
	Matrix = r.Matrix;
	Gradient = r.Gradient;
	bitmap = r.bitmap;
	ShapeBounds = r.ShapeBounds;
	Color = r.Color;
	FillStyleType = r.FillStyleType;
	version = r.version;
	return *this;
}

bool FILLSTYLE::operator==(const FILLSTYLE& r) const
{
	if (FillStyleType != r.FillStyleType ||
		version != r.version ||
		!(ShapeBounds == r.ShapeBounds))
		return false;
	switch (FillStyleType)
	{
		case SOLID_FILL:
			return Color == r.Color;
		case LINEAR_GRADIENT:
		case RADIAL_GRADIENT:
		case FOCAL_RADIAL_GRADIENT:
			return Matrix == r.Matrix && Gradient == r.Gradient;
		default:
			return bitmap == r.bitmap;
	}

}

LINESTYLE2::LINESTYLE2(const LINESTYLE2& r):StartCapStyle(r.StartCapStyle),JointStyle(r.JointStyle),HasFillFlag(r.HasFillFlag),
	NoHScaleFlag(r.NoHScaleFlag),NoVScaleFlag(r.NoVScaleFlag),PixelHintingFlag(r.PixelHintingFlag),
	Width(r.Width),MiterLimitFactor(r.MiterLimitFactor),Color(r.Color),
	FillType(r.FillType),version(r.version)
{
}

LINESTYLE2::~LINESTYLE2()
{
}

LINESTYLE2& LINESTYLE2::operator=(const LINESTYLE2& r)
{
	StartCapStyle=r.StartCapStyle;
	JointStyle=r.JointStyle;
	HasFillFlag=r.HasFillFlag;
	NoHScaleFlag=r.NoHScaleFlag;
	NoVScaleFlag=r.NoVScaleFlag;
	PixelHintingFlag=r.PixelHintingFlag;
	NoClose=r.NoClose;
	EndCapStyle=r.EndCapStyle;
	Width=r.Width;
	MiterLimitFactor=r.MiterLimitFactor;
	Color=r.Color;
	FillType=r.FillType;
	version=r.version;
	return *this;
}
bool LINESTYLE2::operator==(const LINESTYLE2& r) const
{
	return StartCapStyle==r.StartCapStyle
			&& JointStyle==r.JointStyle
			&& HasFillFlag==r.HasFillFlag
			&& NoHScaleFlag==r.NoHScaleFlag
			&& NoVScaleFlag==r.NoVScaleFlag
			&& PixelHintingFlag==r.PixelHintingFlag
			&& NoClose==r.NoClose
			&& EndCapStyle==r.EndCapStyle
			&& Width==r.Width
			&& MiterLimitFactor==r.MiterLimitFactor
			&& Color==r.Color
			&& FillType==r.FillType
			&& version==r.version;
}

nsNameAndKind::nsNameAndKind(SystemState* sys,const tiny_string& _name, NS_KIND _kind)
{
	nsNameId = sys->getUniqueStringId(_name);
	nsNameAndKindImpl tmp(nsNameId, _kind);
	sys->getUniqueNamespaceId(tmp, nsRealId, nsId);
	kind = _kind;
}

nsNameAndKind::nsNameAndKind(SystemState* sys,const char* _name, NS_KIND _kind)
{
	nsNameId = sys->getUniqueStringId(_name);
	nsNameAndKindImpl tmp(nsNameId, _kind);
	sys->getUniqueNamespaceId(tmp, nsRealId, nsId);
	kind = _kind;
}

nsNameAndKind::nsNameAndKind(SystemState* sys,uint32_t _nameId, NS_KIND _kind)
{
	nsNameAndKindImpl tmp(_nameId, _kind);
	sys->getUniqueNamespaceId(tmp, nsRealId, nsId);
	nsNameId = _nameId;
	kind = _kind;
}
nsNameAndKind::nsNameAndKind(SystemState* sys,uint32_t _nameId, NS_KIND _kind,ApplicationDomain* appDomain)
{
	assert(_kind==PROTECTED_NAMESPACE);
	nsNameAndKindImpl tmp(_nameId, _kind,appDomain);
	sys->getUniqueNamespaceId(tmp, nsRealId, nsId);
	nsNameId = _nameId;
	kind = _kind;
}
nsNameAndKind::nsNameAndKind(SystemState* sys, uint32_t _nameId, uint32_t _baseId, NS_KIND _kind,ApplicationDomain* appDomain)
{
	assert(_kind==PROTECTED_NAMESPACE);
	nsId=_baseId;
	nsNameAndKindImpl tmp(_nameId, _kind, appDomain, nsId);
	uint32_t tmpId;
	sys->getUniqueNamespaceId(tmp, nsRealId, tmpId);
	assert(tmpId==_baseId);
	nsNameId = _nameId;
	kind = _kind;
}

nsNameAndKind::nsNameAndKind(ABCContext* c, uint32_t nsContextIndex)
{
	const namespace_info& ns=c->constant_pool.namespaces[nsContextIndex];
	nsNameId=c->getString(ns.name);
	nsNameAndKindImpl tmp(nsNameId, (NS_KIND)(int)ns.kind,((NS_KIND)(int)ns.kind)==PROTECTED_NAMESPACE ? c->applicationDomain : nullptr);
	//Give an id hint, in case the namespace is created in the map
	c->applicationDomain->getSystemState()->getUniqueNamespaceId(tmp, c->namespaceBaseId+nsContextIndex, nsRealId, nsId);
	//Special handling for private namespaces, they are always compared by id
	if(ns.kind==PRIVATE_NAMESPACE)
		nsId=c->namespaceBaseId+nsContextIndex;
	kind = (NS_KIND)(int)ns.kind;
}

nsNameAndKindImpl::nsNameAndKindImpl(uint32_t _nameId, NS_KIND _kind, ApplicationDomain* appDomain, uint32_t b)
  : nameId(_nameId),kind(_kind),baseId(b),applicationDomain(appDomain)
{
	if (kind != NAMESPACE &&
	    kind != PACKAGE_NAMESPACE &&
	    kind != PACKAGE_INTERNAL_NAMESPACE &&
	    kind != PROTECTED_NAMESPACE &&
	    kind != EXPLICIT_NAMESPACE &&
	    kind != STATIC_PROTECTED_NAMESPACE &&
	    kind != PRIVATE_NAMESPACE)
	{
		//I have seen empty namespace with kind 0. For other
		//namespaces we should not get here.
		if (nameId != BUILTIN_STRINGS::EMPTY)
			LOG(LOG_ERROR, "Invalid namespace kind, converting to public namespace");
		kind = NAMESPACE;
	}
}

RGB::RGB(const tiny_string& colorstr):Red(0),Green(0),Blue(0)
{
	if (colorstr.empty())
		return;

	const char *s = colorstr.raw_buf();
	if (s[0] == '#')
		s++;

	int64_t color = strtoll(s, nullptr, 16);
	Red = (color >> 16) & 0xFF;
	Green = (color >> 8) & 0xFF;
	Blue = color & 0xFF;
}

tiny_string RGB::toString() const
{
	ostringstream ss;
	ss << "#" << std::hex << std::setfill('0') << 
		std::setw(2) << (int)Red << 
		std::setw(2) << (int)Green << 
		std::setw(2) << (int)Blue;

	return ss.str();
}

tiny_string RGBA::toString(bool includeAlpha) const
{
	ostringstream ss;
	ss << "#" << std::hex << std::setfill('0') <<
		std::setw(2) << (int)Red <<
		std::setw(2) << (int)Green <<
		std::setw(2) << (int)Blue;
	if (includeAlpha)
		ss <<std::setw(2) << (int)Alpha;

	return ss.str();
}

RGBA RGBA::premul(uint8_t alpha) const
{
	return RGBA((toRGB() * alpha + 0x7f) / 0xff, Alpha);
}

// values taken from ruffle, see https://github.com/ruffle-rs/ruffle/blob/master/core/src/bitmap/bitmap_data.rs
static constexpr uint32_t FLASH_PREMUL_FACTOR[256] =
{
	0, 16678912, 8339456, 5559638, 4169728, 3335783, 2779819, 2386603, 2086230, 1855488,
	1667892, 1518251, 1391151, 1285234, 1193302, 1111928, 1043895, 981113, 927744, 879275,
	834621, 795535, 759126, 726358, 695839, 668183, 642538, 618737, 596651, 576171, 555964,
	538706, 522104, 506319, 490557, 477321, 464038, 451353, 439544, 428244, 417582, 407500,
	397768, 388535, 379630, 371117, 363179, 355235, 348050, 340965, 334052, 327038, 321269,
	315077, 309159, 303586, 298189, 293092, 287981, 283080, 278251, 273892, 269268, 265179,
	261087, 256971, 253160, 249322, 245508, 242164, 238575, 235245, 231859, 228848, 225785,
	222712, 219616, 216827, 213985, 211432, 208835, 206075, 203750, 201196, 198895, 196223,
	194301, 191987, 189686, 187636, 185559, 183426, 181453, 179444, 177638, 175855, 174054,
	171948, 170489, 168695, 166889, 165365, 163519, 162045, 160508, 158970, 157429, 156150,
	154610, 153081, 151803, 150511, 148986, 147709, 146420, 145116, 143868, 142586, 141545,
	140277, 139194, 137957, 136954, 135676, 134652, 133621, 132604, 131577, 130552, 129527,
	128508, 127476, 126451, 125432, 124670, 123645, 122818, 121847, 121082, 120060, 119288,
	118263, 117502, 116720, 115967, 115195, 114424, 113655, 112893, 112125, 111356, 110563,
	109811, 109048, 108287, 107766, 107004, 106236, 105724, 104953, 104434, 103676, 102904,
	102375, 101879, 101119, 100604, 99834, 99321, 98813, 98112, 97533, 97019, 96509, 95994,
	95486, 94713, 94185, 93689, 93179, 92667, 92149, 91643, 91129, 90621, 90068, 89597,
	89342, 88829, 88318, 87804, 87294, 87034, 86523, 85994, 85499, 85245, 84732, 84222,
	83956, 83450, 82937, 82685, 82173, 81840, 81405, 80889, 80638, 80127, 79862, 79354,
	79103, 78590, 78332, 78077, 77565, 77308, 76795, 76541, 76284, 75766, 75518, 75262,
	74748, 74493, 74238, 73691, 73470, 73214, 72959, 72447, 72189, 71935, 71671, 71166,
	70911, 70651, 70399, 70140, 69886, 69615, 69116, 68861, 68603, 68350, 68093, 67839,
	67576, 67326, 67070, 66813, 66556, 66302, 66046, 65791, 65408,
};

RGBA RGBA::unPremul(uint8_t alpha) const
{
	auto alphaFactor = FLASH_PREMUL_FACTOR[Alpha];
	return RGBA
	(
		uint32_t(Red * alphaFactor + 0x8000) >> 16,
		uint32_t(Green * alphaFactor + 0x8000) >> 16,
		uint32_t(Blue * alphaFactor + 0x8000) >> 16,
		Alpha
	);
}

std::istream& lightspark::operator>>(std::istream& stream, SOUNDINFO& v)
{
	BitStream bs(stream);
	UB(2,bs); // reserved
	v.SyncStop = UB(1,bs);
	v.SyncNoMultiple = UB(1,bs);
	bool HasEnvelope = UB(1,bs);
	bool HasLoops = UB(1,bs);
	bool HasOutPoint = UB(1,bs);
	bool HasInPoint = UB(1,bs);
	if (HasInPoint)
		stream >> v.InPoint;
	else
		v.InPoint=0;
	if (HasOutPoint)
		stream >> v.OutPoint;
	else
		v.OutPoint=0;
	if (HasLoops)
		stream >> v.LoopCount;
	else
		v.LoopCount=0;
	if (HasEnvelope)
	{
		UI8 EnvPoints;
		stream >> EnvPoints;
		for (unsigned int i = 0; i < EnvPoints;i++)
		{
			SOUNDENVELOPE env;
			stream >> env.Pos44;
			stream >> env.LeftLevel;
			stream >> env.RightLevel;
			v.SoundEnvelope.push_back(env);
		}
	}
	return stream;
}

std::istream& lightspark::operator>>(std::istream& stream, BUTTONCONDACTION& v)
{
	stream >> v.CondActionSize;
	BitStream bs(stream);
	v.CondIdleToOverDown = UB(1,bs);
	v.CondOutDownToIdle = UB(1,bs);
	v.CondOutDownToOverDown = UB(1,bs);
	v.CondOverDownToOutDown = UB(1,bs);
	v.CondOverDownToOverUp = UB(1,bs);
	v.CondOverUpToOverDown = UB(1,bs);
	v.CondOverUpToIdle = UB(1,bs);
	v.CondIdleToOverUp = UB(1,bs);
	v.CondKeyPress = UB(7,bs);
	v.CondOverDownToIdle = UB(1,bs);

	return stream;
}

SHAPE::~SHAPE()
{
}

FILTER::FILTER(const FILTER& f):FilterID(f.FilterID)
{
	switch (FilterID)
	{
		case FILTER_DROPSHADOW:
			DropShadowFilter = f.DropShadowFilter;
			break;
		case FILTER_BLUR:
			BlurFilter = f.BlurFilter;
			break;
		case FILTER_GLOW:
			GlowFilter = f.GlowFilter;
			break;
		case FILTER_BEVEL:
			BevelFilter = f.BevelFilter;
			break;
		case FILTER_GRADIENTGLOW:
			GradientGlowFilter = f.GradientGlowFilter;
			break;
		case FILTER_CONVOLUTION:
			ConvolutionFilter = f.ConvolutionFilter;
			break;
		case FILTER_COLORMATRIX:
			ColorMatrixFilter = f.ColorMatrixFilter;
			break;
		case FILTER_GRADIENTBEVEL:
			GradientBevelFilter = f.GradientBevelFilter;
			break;
	}
}
FILTER& FILTER::operator=(const FILTER& f)
{
	FilterID = f.FilterID;
	switch (FilterID)
	{
		case FILTER_DROPSHADOW:
			DropShadowFilter = f.DropShadowFilter;
			break;
		case FILTER_BLUR:
			BlurFilter = f.BlurFilter;
			break;
		case FILTER_GLOW:
			GlowFilter = f.GlowFilter;
			break;
		case FILTER_BEVEL:
			BevelFilter = f.BevelFilter;
			break;
		case FILTER_GRADIENTGLOW:
			GradientGlowFilter = f.GradientGlowFilter;
			break;
		case FILTER_CONVOLUTION:
			ConvolutionFilter = f.ConvolutionFilter;
			break;
		case FILTER_COLORMATRIX:
			ColorMatrixFilter = f.ColorMatrixFilter;
			break;
		case FILTER_GRADIENTBEVEL:
			GradientBevelFilter = f.GradientBevelFilter;
			break;
	}
	return *this;
}
