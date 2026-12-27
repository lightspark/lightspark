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

#ifndef ASOBJECT_H
#define ASOBJECT_H 1

#include "swftypes.h"
#include <unordered_map>
#include <unordered_set>
#include <limits>

#define ASFUNCTION_ATOM(name) \
	static void name(asAtom& ret,ASWorker* wrk, asAtom& , asAtom* args, const unsigned int argslen)

/* declare setter/getter and associated member variable */
#define ASPROPERTY_GETTER(type,name) \
	type name; \
	ASFUNCTION_ATOM( _getter_##name)

#define ASPROPERTY_GETTER_ATOM(name) \
	asAtom name=asAtomHandler::invalidAtom; \
	ASFUNCTION_ATOM( _getter_##name)

#define ASPROPERTY_SETTER(type,name) \
	type name; \
	ASFUNCTION_ATOM( _setter_##name)

#define ASPROPERTY_GETTER_SETTER(type, name) \
	type name; \
	ASFUNCTION_ATOM( _getter_##name); \
	ASFUNCTION_ATOM( _setter_##name)

#define ASPROPERTY_GETTER_SETTER_ATOM(name) \
	asAtom name=asAtomHandler::invalidAtom; \
	ASFUNCTION_ATOM( _getter_##name); \
	ASFUNCTION_ATOM( _setter_##name)

#define ASPROPERTY_STATIC(type, class, name) \
	type static_##class##_##name

/* declare setter/getter for already existing member variable */
#define ASFUNCTION_GETTER(name) \
	ASFUNCTION_ATOM( _getter_##name)

#define ASFUNCTION_SETTER(name) \
	ASFUNCTION_ATOM( _setter_##name)

#define ASFUNCTION_GETTER_SETTER(name) \
	ASFUNCTION_ATOM( _getter_##name); \
	ASFUNCTION_ATOM( _setter_##name)


using namespace std;
namespace lightspark
{

class ASObject;
class ASWorker;
class IFunction;
class Function;
template<class T> class Class;
class Class_base;
class ByteArray;
class Loader;
class Type;
class ABCContext;
class SystemState;
class SyntheticFunction;
class SoundTransform;
class KeyboardEvent;
class EventDispatcher;
class MouseEvent;
class Event;
struct call_context;

#define FREELIST_SIZE 16
struct asfreelist
{
	ASObject* freelist[FREELIST_SIZE];
	int freelistsize;
	asfreelist():freelistsize(0) {}
	~asfreelist();

	inline ASObject* getObjectFromFreeList();
	inline bool pushObjectToFreeList(ASObject *obj);
};


extern SystemState* getSys();
extern ASWorker* getWorker();

enum CONST_ALLOWED_FLAG { CONST_ALLOWED=0, CONST_NOT_ALLOWED };
enum METHOD_TYPE { NORMAL_METHOD=0, SETTER_METHOD=1, GETTER_METHOD=2 };
//for toPrimitive
enum TP_HINT { NO_HINT, NUMBER_HINT, STRING_HINT };
enum TRAIT_KIND { NO_CREATE_TRAIT=0, DECLARED_TRAIT=1, DYNAMIC_TRAIT=2, INSTANCE_TRAIT=5, CONSTANT_TRAIT=9 /* constants are also declared traits */ };
enum GET_VARIABLE_RESULT {GETVAR_NORMAL=0x00, GETVAR_CACHEABLE=0x01, GETVAR_ISGETTER=0x02, GETVAR_ISCONSTANT=0x04, GETVAR_ISINCREFFED=0x08};
enum GET_VARIABLE_OPTION {NONE=0x00, SKIP_IMPL=0x01, FROM_GETLEX=0x02, DONT_CALL_GETTER=0x04, NO_INCREF=0x08, DONT_CHECK_CLASS=0x10, DONT_CHECK_PROTOTYPE=0x20};


// asAtom is a 64bit value that uses NaN boxing to store non-double values:
// non-double values are stored as follows:
// - the 13 most significant bits are set to 1 to indicate a NaN value
// - the next 3 bits indicate the type of the value
// - the other 48 bits contain the data interpreted based on the type
// - as we only have 48 bits for data, object pointers need do be allocated memory-aligned to 16bit
// so we can use the lower 3 bits to indicate the type
// layout of the five most significant nibbles:
// nnnn nnnn nnnn nddd dddd dddd: number value, if at least one n is 0
// 1111 1111 1111 1001 0000 dddd: invalid atom
// 1111 1111 1111 1001 0100 dddd: null
// 1111 1111 1111 1001 0010 dddd: undefined
// 1111 1111 1111 1001 0001 bddd: bool (b indicates true/false)
// 1111 1111 1111 1001 1000 dddd: StringID
// 1111 1111 1111 1010 dddd dddd: uint
// 1111 1111 1111 1011 dddd dddd: int
// 1111 1111 1111 1100 dddd dddd: ASString
// 1111 1111 1111 1101 dddd dddd: (U)IntegerPtr
// 1111 1111 1111 1110 dddd dddd: NumberPtr
// 1111 1111 1111 1111 dddd dddd: ASObject



#define ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID 0xfff9000000000000
#define ATOM_UINTEGER 0xfffa000000000000
#define ATOM_INTEGER 0xfffb000000000000
#define ATOM_STRINGPTR 0xfffc000000000000
#define ATOM_U_INTEGERPTR 0xfffd000000000000
#define ATOM_NUMBERPTR 0xfffe000000000000
#define ATOM_OBJECTPTR 0xffff000000000000

class asAtomHandler
{
private:
#define ATOMTYPE_STRINGID_BIT 0x800000000000
#define ATOMTYPE_NULL_BIT 0x400000000000
#define ATOMTYPE_UNDEFINED_BIT 0x200000000000
#define ATOMTYPE_BOOL_BIT 0x100000000000
#define ATOMTYPE_BOOL_VALUE_BIT 0x080000000000
#define ATOMTYPE_BIT_FLAGS (ATOMTYPE_STRINGID_BIT|ATOMTYPE_NULL_BIT|ATOMTYPE_UNDEFINED_BIT|ATOMTYPE_BOOL_BIT)
#define ATOMTYPE_OBJECT_BITS 0xfff4000000000000
#define ATOMTYPE_TYPE_BITS 0xffff000000000000
#define ATOMTYPE_32BIT_BITS 0xffffffff
#ifdef LIGHTSPARK_64
#define ATOMTYPE_POINTER_BITS 0x0000ffffffffffffffff
#else
#define ATOMTYPE_POINTER_BITS 0x000000000000ffffffff
#endif

	static void decRef(asAtom& a);
	static void replaceBool(asAtom &a, ASObject* obj);
	static bool Boolean_concrete_string(asAtom &a);
	static TRISTATE isLessIntern(asAtom& a, ASWorker* w, asAtom& v2);
	static bool isEqualIntern(asAtom& a, ASWorker* w, asAtom& v2);
public:
	static FORCE_INLINE asAtom fromType(SWFOBJECT_TYPE _t)
	{
		asAtom a=asAtomHandler::invalidAtom;
		switch (_t)
		{
			case T_INVALID:
				a.uintval=ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID;
				break;
			case T_UNDEFINED:
				a.uintval=ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_UNDEFINED_BIT;
				break;
			case T_NULL:
				a.uintval=ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_NULL_BIT;
				break;
			case T_BOOLEAN:
				a.uintval=ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_BOOL_BIT;
				break;
			case T_NUMBER:
				a.uintval=ATOM_NUMBERPTR;
				break;
			case T_INTEGER:
				a.uintval=ATOM_INTEGER;
				break;
			case T_UINTEGER:
				a.uintval=ATOM_UINTEGER;
				break;
			case T_STRING:
				a.uintval=ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_STRINGID_BIT;
				break;
			default:
				a.uintval=ATOM_OBJECTPTR;
				break;
		}
		return a;
	}
	static FORCE_INLINE asAtom fromInt(int32_t val)
	{
		asAtom a=asAtomHandler::invalidAtom;
		a.uintval = ((((int64_t)val)&0xffffffff)|ATOM_INTEGER);
		return a;
	}
	static FORCE_INLINE asAtom fromUInt(uint32_t val)
	{
		asAtom a=asAtomHandler::invalidAtom;
		a.uintval = ((((uint64_t)val)&0xffffffff)|ATOM_UINTEGER);
		return a;
	}
	static FORCE_INLINE asAtom fromNumber(number_t val)
	{
		asAtom a=asAtomHandler::invalidAtom;
		a.dval = val;
		return a;
	}

	static FORCE_INLINE asAtom fromBool(bool val)
	{
		asAtom a=asAtomHandler::invalidAtom;
		a.uintval =(ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_BOOL_BIT | (val ? ATOMTYPE_BOOL_VALUE_BIT : 0));
		return a;
	}
	static ASObject* toObject(asAtom& a, ASWorker* wrk, bool isconstant=false);
	// returns NULL if this atom is a primitive;
	static FORCE_INLINE ASObject* getObject(const asAtom& a);
	static FORCE_INLINE ASObject* getObjectNoCheck(const asAtom& a);
	static FORCE_INLINE void resetCached(const asAtom& a);
	static FORCE_INLINE asAtom fromObject(ASObject* obj)
	{
		asAtom a=asAtomHandler::invalidAtom;
		if (obj)
			replace(a,obj);
		return a;
	}
	static FORCE_INLINE asAtom fromObjectNoPrimitive(ASObject* obj);
	static FORCE_INLINE asAtom fromStringID(uint32_t sID)
	{
		asAtom a=asAtomHandler::invalidAtom;
		a.uintval= uint64_t(sID)|ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID|ATOMTYPE_STRINGID_BIT;
		return a;
	}
	// only use this for strings that should get an internal stringID
	static asAtom fromString(SystemState *sys, const tiny_string& s);
	static asAtom getClosureAtom(asAtom& a, asAtom defaultAtom);
	static asAtom undefinedAtom;
	static asAtom nullAtom;
	static asAtom invalidAtom;
	static asAtom trueAtom;
	static asAtom falseAtom;
	/*
	 * Calls this function with the given object and args.
	 * if args_refcounted is true, one reference of obj and of each arg is consumed by this method.
	 * Return the asAtom the function returned.
	 * if coerceresult is false, the result of the function will not be coerced into the type provided by the method_info
	 */
	static void callFunction(asAtom& caller, ASWorker* wrk, asAtom& ret, asAtom &obj, asAtom *args, uint32_t num_args, bool args_refcounted, bool coerceresult=true, bool coercearguments=true, bool isAVM1InternalCall=false);
	static multiname* getVariableByMultiname(asAtom& a, asAtom &ret, const multiname& name, ASWorker* wrk, bool& canCache, GET_VARIABLE_OPTION opt);
	static void getVariableByInteger(asAtom& a, asAtom &ret, int index, ASWorker* wrk);
	static bool hasPropertyByMultiname(const asAtom& a, const multiname& name, bool considerDynamic, bool considerPrototype, ASWorker* wrk);
	static GET_VARIABLE_RESULT AVM1getVariableByMultiname(const asAtom& a,asAtom& ret, const multiname& name, GET_VARIABLE_OPTION opt, ASWorker* wrk, bool isSlashPath);
	static bool AVM1setVariableByMultiname(const asAtom& a,multiname& name, asAtom& value, CONST_ALLOWED_FLAG allowConst, ASWorker* wrk);
	static Class_base* getClass(const asAtom& a,SystemState *sys, bool followclass=true);
	static bool canCacheMethod(asAtom& a,const multiname* name);
	static void fillMultiname(asAtom& a, ASWorker *wrk, multiname& name);
	static void replace(asAtom& a,ASObject* obj);
	static FORCE_INLINE void set(asAtom& a,const asAtom& b)
	{
		a.uintval = b.uintval;
	}
	static bool stringcompare(asAtom& a, ASWorker* wrk, uint32_t stringID);
	static bool functioncompare(asAtom& a, ASWorker* wrk, asAtom& v2);
	static std::string toDebugString(const asAtom a);
	static FORCE_INLINE void applyProxyProperty(asAtom& a,SystemState *sys, multiname& name);
	static FORCE_INLINE TRISTATE isLess(asAtom& a, ASWorker* wrk, asAtom& v2);
	static asAtom AVM1isLess(asAtom& a, ASWorker* wrk, asAtom& v2);
	static FORCE_INLINE bool isEqual(asAtom& a, ASWorker* wrk, asAtom& v2);
	static bool AVM1isEqual(asAtom& v1, asAtom& v2, ASWorker* wrk);
	static FORCE_INLINE bool isEqualStrict(asAtom& a, ASWorker* wrk, asAtom& v2);
	static bool AVM1isEqualStrict(asAtom& a, asAtom& b, ASWorker* wrk);
	static FORCE_INLINE LIGHTSPARK_ATOM_VALTYPE getType(const asAtom& a)
	{
		return a.uintval & ATOMTYPE_TYPE_BITS;
	}
	static FORCE_INLINE bool isSameType(const asAtom& a, const asAtom& b)
	{
		return
		(
			isExactSameType(a, b) ||
			(isNumeric(a) && isNumeric(b)) ||
			(isString(a) && isString(b))
		);
	}
	static call_context* getCallContext(ASWorker* wrk);
	static FORCE_INLINE bool isExactSameType(const asAtom& a, const asAtom& b)
	{
		if (getType(a) == getType(b))
		{
			switch (getType(a))
			{
				case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
					return (a.uintval & (ATOMTYPE_BIT_FLAGS|ATOMTYPE_BOOL_VALUE_BIT)) == (b.uintval & (ATOMTYPE_BIT_FLAGS|ATOMTYPE_BOOL_VALUE_BIT));
				default:
					return true;
			}
		}
		return false;
	}
	static FORCE_INLINE bool isConstructed(const asAtom& a);
	static FORCE_INLINE bool isPrimitive(const asAtom& a);
	static FORCE_INLINE bool isNumeric(const asAtom& a);
	static FORCE_INLINE bool isNumber(const asAtom& a);
	static FORCE_INLINE bool isNumberPtr(const asAtom& a);
	static FORCE_INLINE bool isValid(const asAtom& a) { return a.uintval!=(ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID); }
	static FORCE_INLINE bool isInvalid(const asAtom& a) { return a.uintval==(ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID); }
	static FORCE_INLINE bool isNull(const asAtom& a) { return (a.uintval&(ATOMTYPE_TYPE_BITS|ATOMTYPE_BIT_FLAGS)) == (ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID|ATOMTYPE_NULL_BIT); }
	static FORCE_INLINE bool isUndefined(const asAtom& a) { return (a.uintval&(ATOMTYPE_TYPE_BITS|ATOMTYPE_BIT_FLAGS)) == (ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID|ATOMTYPE_UNDEFINED_BIT); }
	static FORCE_INLINE bool isNullOrUndefined(const asAtom& a) { return isNull(a) || isUndefined(a); }
	static FORCE_INLINE bool isBool(const asAtom& a) { return (a.uintval&(ATOMTYPE_TYPE_BITS|ATOMTYPE_BIT_FLAGS)) == (ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID|ATOMTYPE_BOOL_BIT); }
	static FORCE_INLINE bool isInteger(const asAtom& a);
	static FORCE_INLINE bool isUInteger(const asAtom& a);
	static FORCE_INLINE bool isObject(const asAtom& a) { return (a.uintval & ATOMTYPE_OBJECT_BITS) == ATOMTYPE_OBJECT_BITS; }
	static FORCE_INLINE bool isObjectPtr(const asAtom& a) { return (a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_OBJECTPTR; }
	static FORCE_INLINE bool isFunction(const asAtom& a);
	static FORCE_INLINE bool isString(const asAtom& a);
	static FORCE_INLINE bool isStringID(const asAtom& a) { return (a.uintval& (ATOMTYPE_TYPE_BITS|ATOMTYPE_BIT_FLAGS)) == (ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID|ATOMTYPE_STRINGID_BIT); }
	static FORCE_INLINE bool isQName(const asAtom& a);
	static FORCE_INLINE bool isNamespace(const asAtom& a);
	static FORCE_INLINE bool isArray(const asAtom& a);
	static FORCE_INLINE bool isClass(const asAtom& a);
	static FORCE_INLINE bool isTemplate(const asAtom& a);
	static FORCE_INLINE bool isAccessible(const asAtom& a);
	static FORCE_INLINE bool isAccessibleObject(const asAtom& a);
	static FORCE_INLINE SWFOBJECT_TYPE getObjectType(const asAtom& a);
	static FORCE_INLINE bool checkArgumentConversion(const asAtom& a,const asAtom& obj);
	static FORCE_INLINE bool checkArgumentConversionSubtype(uint32_t subtype,const asAtom& obj);
	static asAtom asTypelate(asAtom& a, asAtom& b, ASWorker* wrk);
	static bool isTypelate(asAtom& a,ASObject* type);
	static bool isTypelate(asAtom& a,asAtom& t);
	static bool AVM1toPrimitive(asAtom& ret, ASWorker* wrk, bool& isRefCounted, const TP_HINT& hint = NO_HINT);
	static FORCE_INLINE number_t getNumber(ASWorker* wrk, const asAtom& a);
	static FORCE_INLINE number_t toNumber(const asAtom& a);
	static inline number_t AVM1toNumber(const asAtom& a, uint32_t swfversion, bool primitiveHint = false);
	static FORCE_INLINE bool AVM1toBool(asAtom& a, ASWorker* wrk, uint32_t swfversion);
	static FORCE_INLINE int32_t toInt(const asAtom& a);
	static FORCE_INLINE int32_t toIntStrict(ASWorker* wrk, const asAtom& a);
	static FORCE_INLINE int64_t toInt64(const asAtom& a);
	static FORCE_INLINE uint32_t toUInt(const asAtom& a);
	static FORCE_INLINE uint32_t getUInt(ASWorker* wrk, asAtom& a);
	static void getStringView(tiny_string& res, const asAtom &a, ASWorker* wrk); // this doesn't deep copy the data buffer if parameter a is an ASString
	static tiny_string toString(const asAtom &a, ASWorker* wrk, bool fromAVM1add2=false);
	static tiny_string toErrorString(const asAtom& a, ASWorker* wrk); // returns string in format needed as argument in error messages
	static tiny_string AVM1toString(const asAtom &a, ASWorker* wrk, bool fortrace=false);
	static uint32_t AVM1toStringId(const asAtom &a, ASWorker* wrk, bool casesensitive);
	static tiny_string toLocaleString(const asAtom &a, ASWorker* wrk);
	static uint32_t toStringId(asAtom &a, ASWorker* wrk);
	static FORCE_INLINE asAtom typeOf(asAtom& a);
	static bool Boolean_concrete(asAtom& a);
	static bool Boolean_concrete_object(asAtom& a);
	static void convert_b(asAtom& a, bool refcounted);
	static FORCE_INLINE int32_t getInt(const asAtom& a) { assert((a.uintval& ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (a.uintval& ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER); return int32_t(a.uintval & ATOMTYPE_32BIT_BITS); }
	static FORCE_INLINE uint32_t getUInt(const asAtom& a) { assert((a.uintval& ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER || (a.uintval& ATOMTYPE_TYPE_BITS) == ATOM_INTEGER); return a.uintval & ATOMTYPE_32BIT_BITS; }
	static FORCE_INLINE uint32_t getStringId(const asAtom& a) { assert(isStringID(a)); return a.uintval & ATOMTYPE_32BIT_BITS; }
	static FORCE_INLINE void setInt(asAtom& a, int64_t val);
	static FORCE_INLINE void setUInt(asAtom& a, uint32_t val);
	static void setNumber(asAtom& a, number_t val) { a.dval = val; }
	static FORCE_INLINE void setBool(asAtom& a,bool val);
	static FORCE_INLINE void setNull(asAtom& a);
	static FORCE_INLINE void setUndefined(asAtom& a);
	static void setFunction(asAtom& a, ASObject* obj, const asAtom& closure, ASWorker* wrk);
	static FORCE_INLINE bool increment(asAtom& a, ASWorker* wrk, bool replace);
	static FORCE_INLINE bool decrement(asAtom& a, ASWorker* wrk, bool refplace);
	static FORCE_INLINE void increment_i(asAtom& a, int32_t amount=1);
	static FORCE_INLINE void decrement_i(asAtom& a, int32_t amount=1);
	static bool add(asAtom& a, asAtom& v2, ASWorker *wrk, bool forceint);
	static void addreplace(asAtom& ret, ASWorker* wrk, asAtom &v1, asAtom &v2, bool forceint);
	static bool AVM1add(asAtom& a, asAtom& v2, ASWorker *wrk, bool forceint);
	static FORCE_INLINE void bitnot(asAtom& a);
	static FORCE_INLINE void subtract(asAtom& a, ASWorker *wrk, asAtom& v2, bool forceint);
	static FORCE_INLINE void subtractreplace(asAtom& ret, ASWorker* wrk, const asAtom& v1, const asAtom& v2, bool forceint);
	static FORCE_INLINE void multiply(asAtom& a,ASWorker* wrk,asAtom& v2,bool forceint);
	static FORCE_INLINE void multiplyreplace(asAtom& ret, ASWorker* wrk, const asAtom& v1, const asAtom &v2, bool forceint);
	static FORCE_INLINE void divide(asAtom& a,ASWorker* wrk,asAtom& v2,bool forceint);
	static FORCE_INLINE void dividereplace(asAtom& ret, ASWorker* wrk,const asAtom& v1, const asAtom& v2,bool forceint);
	static FORCE_INLINE void modulo(asAtom& a,asAtom& v2,bool forceint);
	static FORCE_INLINE void moduloreplace(asAtom& ret, ASWorker* wrk, const asAtom& v1, const asAtom &v2, bool forceint);
	static FORCE_INLINE void lshift(asAtom& a, ASWorker* wrk,asAtom& v1);
	static FORCE_INLINE void rshift(asAtom& a, ASWorker* wrk,asAtom& v1);
	static FORCE_INLINE void urshift(asAtom& a, ASWorker* wrk,asAtom& v1);
	static FORCE_INLINE void bit_and(asAtom& a,asAtom& v1);
	static FORCE_INLINE void bit_or(asAtom& a,asAtom& v1);
	static FORCE_INLINE void bit_xor(asAtom& a, asAtom& v1);
	static FORCE_INLINE void _not(asAtom& a);
	static FORCE_INLINE void negate_i(asAtom& a);
	static FORCE_INLINE void add_i(asAtom& a,asAtom& v2);
	static FORCE_INLINE void subtract_i(asAtom& a,asAtom& v2);
	static FORCE_INLINE void multiply_i(asAtom& a,asAtom& v2);
	static void serialize(ByteArray* out, std::map<tiny_string, uint32_t>& stringMap,
						  std::map<const ASObject*, uint32_t>& objMap,
						  std::map<const Class_base*, uint32_t>& traitsMap, ASWorker* wrk,
						  asAtom& a);
	template<class T> static bool is(const asAtom& a);
	template<class T> static T* as(const asAtom& a)
	{
		assert(isObject(a));
		return static_cast<T*>((void*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS) & ATOMTYPE_POINTER_BITS)));
	}
};
#define ASATOM_INCREF(a) if (asAtomHandler::isAccessibleObject(a)) asAtomHandler::getObjectNoCheck(a)->incRef()
#define ASATOM_INCREF_POINTER(a) if (asAtomHandler::isAccessibleObject(*a)) asAtomHandler::getObjectNoCheck(*a)->incRef()
#define ASATOM_DECREF(a) if (asAtomHandler::isAccessibleObject(a)) { ASObject* obj_b = asAtomHandler::getObjectNoCheck(a); if (!obj_b->getConstant() && !obj_b->getInDestruction()) obj_b->decRef(); }
#define ASATOM_DECREF_POINTER(a) if (asAtomHandler::isAccessibleObject(*a)) { ASObject* obj_b = asAtomHandler::getObject(*a); if (obj_b && !obj_b->getConstant() && !obj_b->getInDestruction()) obj_b->decRef(); }
#define ASATOM_ADDSTOREDMEMBER(a) if (asAtomHandler::isAccessibleObject(a)) { asAtomHandler::getObjectNoCheck(a)->incRef();asAtomHandler::getObjectNoCheck(a)->addStoredMember(); }
#define ASATOM_REMOVESTOREDMEMBER(a) if (asAtomHandler::isAccessibleObject(a)) { asAtomHandler::getObjectNoCheck(a)->removeStoredMember();}
#define ASATOM_PREPARESHUTDOWN(a) if (asAtomHandler::isAccessibleObject(a)) { asAtomHandler::getObjectNoCheck(a)->prepareShutdown();}


struct variable
{
private:
	asAtom var;
public:
	union
	{
		multiname* traitTypemname;
		Type* type;
		void* typeUnion;
	};
	asAtom setter;
	asAtom getter;
	uint32_t nameStringID;
	nsNameAndKind ns;
	uint32_t slotid;
	TRAIT_KIND kind:4;
	bool isResolved:1;
	bool isenumerable:1;
	bool issealed:1;
	bool isfinal:1;
	bool nameIsInteger:1;
	bool varIsRefCounted:1;
	bool isStatic:1; // indicates if this variable is a member of a static ASObject
	bool ignoreswf6:1;

	uint8_t min_swfversion;
	variable(TRAIT_KIND _k,const nsNameAndKind& _ns,bool _nameIsInteger,uint32_t nameID, bool _isStatic)
		: var(asAtomHandler::invalidAtom)
		,typeUnion(nullptr)
		,setter(asAtomHandler::invalidAtom)
		,getter(asAtomHandler::invalidAtom)
		,nameStringID(nameID)
		,ns(_ns)
		,slotid(0)
		,kind(_k)
		,isResolved(false)
		,isenumerable(true)
		,issealed(false)
		,isfinal(false)
		,nameIsInteger(_nameIsInteger)
		,varIsRefCounted(false)
		,isStatic(_isStatic)
		,ignoreswf6(false)
		,min_swfversion(0)
	{}
	variable(TRAIT_KIND _k, asAtom _v, multiname* _t, Type* type, const nsNameAndKind &_ns, bool _isenumerable, bool _nameIsInteger, uint32_t nameID, bool _isStatic);
	void setVar(ASWorker* wrk, asAtom v, bool _isrefcounted = true);
	/*
	 * To be used only if the value is guaranteed to be of the right type
	 */
	void setVarNoCoerce(asAtom &v);
	void setVarFromVariable(variable* v);

	void setResultType(Type* t)
	{
		isResolved=true;
		type=t;
	}
	FORCE_INLINE asAtom getVar()
	{
		return var;
	}
	FORCE_INLINE asAtom* getVarValuePtr()
	{
		return &var;
	}
	FORCE_INLINE bool isRefcountedVar() const
	{
		return varIsRefCounted;
	}
	FORCE_INLINE void resetRefcountedVar()
	{
		varIsRefCounted=false;
	}
	FORCE_INLINE bool isValidVar() const
	{
		return asAtomHandler::isValid(var);
	}
	FORCE_INLINE bool isEqualVar(const asAtom& a) const
	{
		return var.uintval==a.uintval;
	}
	FORCE_INLINE bool isClassVar() const
	{
		return asAtomHandler::isClass(var);
	}
	FORCE_INLINE bool isClassBaseVar() const
	{
		return asAtomHandler::is<Class_base>(var);
	}
	FORCE_INLINE bool isSyntheticFunctionVar() const
	{
		return asAtomHandler::is<SyntheticFunction>(var);
	}
	FORCE_INLINE bool isBuiltinFunctionVar() const
	{
		return asAtomHandler::is<Function>(var);
	}
	FORCE_INLINE bool isFunctionVar() const
	{
		return asAtomHandler::isFunction(var);
	}
	FORCE_INLINE bool isDisplayObjectVar() const
	{
		return asAtomHandler::is<DisplayObject>(var);
	}
	FORCE_INLINE bool isNullVar() const
	{
		return asAtomHandler::isNull(var);
	}
	FORCE_INLINE bool isNullOrUndefinedVar() const
	{
		return asAtomHandler::isNullOrUndefined(var);
	}
	FORCE_INLINE SyntheticFunction* getSyntheticFunctionVar() const
	{
		return asAtomHandler::as<SyntheticFunction>(var);
	}
	FORCE_INLINE IFunction* getFunctionVar() const
	{
		return asAtomHandler::as<IFunction>(var);
	}
	FORCE_INLINE ASObject* getObjectVar() const
	{
		return asAtomHandler::getObject(var);
	}
	FORCE_INLINE bool isAccessibleObjectVar() const
	{
		return asAtomHandler::isAccessibleObject(var);
	}
	void setVarNoCheck(asAtom &v)
	{
		var=v;
		varIsRefCounted=asAtomHandler::isObject(v);
	}

	FORCE_INLINE Class_base* getClassVar(SystemState* sys) const
	{
		return asAtomHandler::getClass(var,sys);
	}
};
// struct used to count cyclic references
struct cyclicmembercount
{
	uint32_t count; // number of references counted
	bool hasmember:1; // indicates if the member object has any references to the main object in its members
	bool ignore:1; // indicates if the member object doesn't have to be checked for cyclic member count and its count should be ignored
	bool ischecked:1;
	bool inchecking:1;
	bool isReachable:1; // indicates if this was already reached by another object during this gc run so it will not be destroyed and doesn't have to be checked again
	FORCE_INLINE void reset()
	{
		count=0;
		hasmember=false;
		ignore=false;
		ischecked=false;
		inchecking=false;
	}
	FORCE_INLINE void resetAll()
	{
		reset();
		isReachable = false;
	}
	cyclicmembercount() : count(0)
		,hasmember(false)
		,ignore(false)
		,ischecked(false)
		,inchecking(false)
		,isReachable(false)
	{
	}
};
// struct used to keep track of entries when executing garbage collection
struct garbagecollectorstate
{
	std::vector<ASObject*> checkedobjects;
	std::vector<ASObject*> objectstack;
	ASObject* startobj;
	bool stopped; // indicates that an object has a member and should be ignored, so we can stop gc for the startobject immediately
	void ignoreCount(ASObject* o);
	bool isIgnored(ASObject* o);
	bool hasMember(ASObject* o);
	void reset();
	void setChecked(ASObject* o);
	garbagecollectorstate(ASObject* _startobj, uint32_t capacity):startobj(_startobj),stopped(false)
	{
		checkedobjects.reserve(capacity);
		objectstack.reserve(capacity);
	}
};

struct varName
{
	uint32_t nameId;
	nsNameAndKind ns;
	varName():nameId(0){}
	varName(uint32_t name, const nsNameAndKind& _ns):nameId(name),ns(_ns){}
	inline bool operator<(const varName& r) const
	{
		//Sort by name first
		if(nameId==r.nameId)
		{
			//Then by namespace
			return ns<r.ns;
		}
		else
			return nameId<r.nameId;
	}
	inline bool operator==(const varName& r) const
	{
		return nameId==r.nameId && ns == r.ns;
	}
};

class variables_map
{
public:
	//Names are represented by strings in the string and namespace pools
	typedef std::unordered_multimap<uint32_t,variable> mapType;
	mapType Variables;
	typedef std::unordered_multimap<uint32_t,variable>::iterator var_iterator;
	typedef std::unordered_multimap<uint32_t,variable>::const_iterator const_var_iterator;
	std::vector<variable*> slots_vars;
	std::vector<variable*> dynamic_vars;
	uint32_t slotcount;
	// indicates if this map was initialized with no variables with non-primitive values
	bool cloneable:1; // indicates if this map was initialized with no variables with non-primitive values
	bool isStatic:1; // indicates if this map belongs to a static ASObject
	variables_map(bool _isStatic)
		:slotcount(0)
		,cloneable(true)
		,isStatic(_isStatic)
	{
	}
	/**
	   Find a variable in the map

	   @param createKind If this is different from NO_CREATE_TRAIT and no variable is found
				a new one is created with the given kind
	   @param traitKinds Bitwise OR of accepted trait kinds
	*/
	variable* findObjVar(uint32_t nameId, const nsNameAndKind& ns, TRAIT_KIND createKind, uint32_t traitKinds, bool isEnumerable=true);
	variable* findObjVar(ASWorker* wrk, const multiname& mname, TRAIT_KIND createKind, uint32_t traitKinds);
	// adds a dynamic variable without checking if a variable with this name already exists
	void setDynamicVarNoCheck(uint32_t nameID, asAtom& v, bool nameIsInteger, bool prepend);
	/**
	 * Const version of findObjVar, useful when looking for getters
	 */
	FORCE_INLINE const variable* findObjVarConst(ASWorker* wrk,const multiname& mname, uint32_t traitKinds, uint32_t* nsRealId = nullptr) const
	{
		if (mname.isEmpty())
			return nullptr;
		uint32_t name=mname.name_type == multiname::NAME_STRING ? mname.name_s_id : mname.normalizedNameId(wrk);
		bool noNS = mname.ns.empty(); // no Namespace in multiname means we don't care about the namespace and take the first match
		const_var_iterator ret=Variables.find(name);
		auto nsIt=mname.ns.cbegin();
		//Find the namespace
		while(ret!=Variables.cend() && ret->first==name)
		{
			//breaks when the namespace is not found
			const nsNameAndKind& ns=ret->second.ns;
			if(noNS || ns==*nsIt || (mname.hasEmptyNS && ns.hasEmptyName()) || (mname.hasBuiltinNS && ns.hasBuiltinName()))
			{
				if(ret->second.kind & traitKinds)
				{
					if (nsRealId)
						*nsRealId = ns.nsRealId;
					return &ret->second;
				}
				else
					return nullptr;
			}
			else
			{
				++nsIt;
				if(nsIt==mname.ns.cend())
				{
					nsIt=mname.ns.cbegin();
					++ret;
				}
			}
		}

		return nullptr;
	}

	//
	FORCE_INLINE variable* findObjVar(ASWorker* wrk,const multiname& mname, uint32_t traitKinds, uint32_t* nsRealId = nullptr)
	{
		if (mname.isEmpty())
			return nullptr;
		uint32_t name=mname.name_type == multiname::NAME_STRING ? mname.name_s_id : mname.normalizedNameId(wrk);
		bool noNS = mname.ns.empty(); // no Namespace in multiname means we don't care about the namespace and take the first match

		var_iterator ret=Variables.find(name);
		auto nsIt=mname.ns.cbegin();
		//Find the namespace
		while(ret!=Variables.cend() && ret->first==name)
		{
			//breaks when the namespace is not found
			const nsNameAndKind& ns=ret->second.ns;
			if(noNS || ns==*nsIt || (mname.hasEmptyNS && ns.hasEmptyName()) || (mname.hasBuiltinNS && ns.hasBuiltinName()))
			{
				if(ret->second.kind & traitKinds)
				{
					if (nsRealId)
						*nsRealId = ns.nsRealId;
					return &ret->second;
				}
				else
					return nullptr;
			}
			else
			{
				++nsIt;
				if(nsIt==mname.ns.cend())
				{
					nsIt=mname.ns.cbegin();
					++ret;
				}
			}
		}

		return nullptr;
	}

	FORCE_INLINE variable* findVarOrSetter(ASWorker* wrk,const multiname& mname, uint32_t traitKinds)
	{
		uint32_t name=mname.name_type == multiname::NAME_STRING ? mname.name_s_id : mname.normalizedNameId(wrk);

		var_iterator ret=Variables.find(name);
		bool noNS = mname.ns.empty(); // no Namespace in multiname means we check for the empty Namespace
		auto nsIt=mname.ns.begin();

		variable* res = nullptr;
		//Find the namespace
		while(ret!=Variables.end() && ret->first==name)
		{
			//breaks when the namespace is not found
			const nsNameAndKind& ns=ret->second.ns;
			if((noNS && ns.hasEmptyName()) || (!noNS && ns==*nsIt))
			{
				if(ret->second.kind & traitKinds)
				{
					res = &ret->second;
					if ((ret->second.isValidVar()) || asAtomHandler::isValid(ret->second.setter))
						return &ret->second;
					else
					{
						if (noNS)
							++ret;
						else
						{
							++nsIt;
							if(nsIt==mname.ns.cend())
							{
								nsIt=mname.ns.cbegin();
								++ret;
							}
						}
					}
				}
				else
					return res;
			}
			else if (noNS)
			{
				++ret;
			}
			else
			{
				++nsIt;
				if(nsIt==mname.ns.cend())
				{
					nsIt=mname.ns.cbegin();
					++ret;
				}
			}
		}
		return res;
	}

	//Initialize a new variable specifying the type (TODO: add support for const)
	void initializeVar(multiname &mname, asAtom &obj, multiname *typemname, ABCContext* context, TRAIT_KIND traitKind, ASObject* mainObj, uint32_t slot_id, bool isenumerable);
	void killObjVar(ASWorker* wrk, const multiname& mname);
	FORCE_INLINE asAtom getSlot(unsigned int n)
	{
		assert_and_throw(n > 0 && n <= slotcount);
		return slots_vars[n-1]->getVar();
	}
	FORCE_INLINE variable* getSlotVar(unsigned int n)
	{
		return slots_vars[n-1];
	}
	FORCE_INLINE asAtom getSlotNoCheck(unsigned int n)
	{
		return slots_vars[n]->getVar();
	}
	FORCE_INLINE TRAIT_KIND getSlotKind(unsigned int n)
	{
		assert_and_throw(n > 0 && n <= slotcount);
		return slots_vars[n-1]->kind;
	}
	Class_base* getSlotType(unsigned int n, lightspark::ABCContext* context);

	uint32_t findInstanceSlotByMultiname(multiname* name, ASWorker* wrk);
	FORCE_INLINE TRISTATE setSlot(ASWorker* wrk, unsigned int n, asAtom &o);
	/*
	 * This version of the call is guarantee to require no type conversion
	 * this is verified at optimization time
	 */
	FORCE_INLINE void setSlotNoCoerce(unsigned int n, asAtom o);

	// copies var and numbervalue from variable without converting numbervalue
	FORCE_INLINE void setSlotFromVariable(unsigned int n, variable* v);

	FORCE_INLINE void initSlot(unsigned int n, variable *v)
	{
		if (n>slots_vars.capacity())
			slots_vars.reserve(n+8);
		if(n>slotcount)
		{
			slots_vars.resize(n);
			slotcount= n;
		}
		v->slotid = n;
		slots_vars[n-1]=v;
	}
	FORCE_INLINE  unsigned int size() const
	{
		return Variables.size();
	}
	uint32_t getNameAt(unsigned int i, bool& nameIsInteger);
	const variable* getValueAt(unsigned int i);
	~variables_map();
	void serialize(ByteArray* out, std::map<tiny_string, uint32_t>& stringMap,
				std::map<const ASObject*, uint32_t>& objMap,
				std::map<const Class_base*, uint32_t>& traitsMap, bool forsharedobject, ASWorker* wrk);
	void dumpVariables();
	void destroyContents();
	void prepareShutdown();
	bool cloneInstance(variables_map& map);
	void removeAllDeclaredProperties();
	bool countCylicMemberReferences(garbagecollectorstate& gcstate, ASObject* parent);
	void insertVar(variable* v, bool prepend=false);
	void removeVar(variable* v);
};

class ASWorker;
class DictionaryTag;

extern ASWorker* getWorker();

class ASObject: public memory_reporter, public RefCountable
{
friend class ABCVm;
friend class ABCContext;
friend class Class_base; //Needed for forced cleanup
friend class Class_inherit;
friend void lookupAndLink(Class_base* c, const tiny_string& name, const tiny_string& interfaceNs);
friend class IFunction; //Needed for clone
friend struct asfreelist;
friend class SystemState;
friend struct variable;
friend class variables_map;
friend class RootMovieClip;
friend class asAtomHandler;
friend class ASWorker;
public:
	asfreelist* objfreelist;
private:
	variables_map Variables;
	// list of ASObjects that are automatically destructed when this ASObject is destructed (used to avoid circular references)
	unordered_set<ASObject*> ownedObjects;
	Class_base* classdef;
	inline const variable* findGettable(const multiname& name, uint32_t* nsRealId = nullptr) const DLL_LOCAL
	{
		const variable* ret=Variables.findObjVarConst(getInstanceWorker(),name,DECLARED_TRAIT|DYNAMIC_TRAIT,nsRealId);
		if(ret)
		{
			//It seems valid for a class to redefine only the setter, so if we can't find
			//something to get, it's ok
			if(!(asAtomHandler::isValid(ret->getter) || ret->isValidVar()))
				ret=nullptr;
		}
		return ret;
	}

	variable* findSettable(const multiname& name, bool* has_getter=nullptr) DLL_LOCAL;
	multiname* proxyMultiName;
	SystemState* sys;
	ASWorker* worker;
	// double-linked list of objects marked for garbage collection
	ASObject* gcNext;
	ASObject* gcPrev;
	std::map<uint32_t,pair<IFunction*,asAtom>> avm1watcherlist;
	AVM1Function* avm1ConstructorFunction; // keeps track of the AVM1 constructor this object was constructed from
protected:
	ASObject(MemoryAccount* m);

	ASObject(const ASObject& o);
	virtual ~ASObject();
	uint32_t stringId;
	ATOMIC_INT32(storedmembercount); // count how often this object is stored as a member of another object (needed for cyclic reference detection)
	ATOMIC_INT32(storedmembercountstatic); // count how often this object is stored as a member of another static object (needed for cyclic reference detection)
	SWFOBJECT_TYPE type;
	CLASS_SUBTYPE subtype;

	bool traitsInitialized:1;
	bool constructIndicator:1;
	bool constructorCallComplete:1; // indicates that the constructor including all super constructors has been called
	bool preparedforshutdown:1;
	bool markedforgarbagecollection:1;
	bool deletedingarbagecollection:1;
	bool hasAddedProperty:1;
	static variable* findSettableImpl(ASWorker* wrk, variables_map& map, const multiname& name, bool* has_getter);
	static FORCE_INLINE const variable* findGettableImplConst(ASWorker* wrk, const variables_map& map, const multiname& name, uint32_t* nsRealId = nullptr)
	{
		const variable* ret=map.findObjVarConst(wrk,name,DECLARED_TRAIT|DYNAMIC_TRAIT,nsRealId);
		if(ret)
		{
			//It seems valid for a class to redefine only the setter, so if we can't find
			//something to get, it's ok
			if(!(asAtomHandler::isValid(ret->getter) || ret->isValidVar()))
				ret=nullptr;
		}
		return ret;
	}
	static FORCE_INLINE variable* findGettableImpl(ASWorker* wrk, variables_map& map, const multiname& name, uint32_t* nsRealId = nullptr)
	{
		variable* ret=map.findObjVar(wrk,name,DECLARED_TRAIT|DYNAMIC_TRAIT,nsRealId);
		if(ret)
		{
			//It seems valid for a class to redefine only the setter, so if we can't find
			//something to get, it's ok
			if(!(asAtomHandler::isValid(ret->getter) || ret->isValidVar()))
				ret=nullptr;
		}
		return ret;
	}

	/*
	   overridden from RefCountable
	   The destruct function is called when the reference count reaches 0 and the object is added to the free list of the class.
	   It should be implemented in all derived classes.
	   It should decRef all referenced objects.
	   It has to reset all data to their default state.
	   It has to call ASObject::destruct() as last instruction
	   The destruct method must be callable multiple time with the same effects (no double frees).
	*/
	bool destruct() override;

	FORCE_INLINE bool destructIntern()
	{
		destroyContents();
		for (auto it = ownedObjects.begin(); it != ownedObjects.end(); it++)
		{
			(*it)->removeStoredMember();
		}
		ownedObjects.clear();
		if (gccounter.isReachable)
			resetGCReachable();
		if (!avm1watcherlist.empty())
			AVM1clearWatcherList();
		avm1ConstructorFunction=nullptr;
		if (proxyMultiName)
		{
			delete proxyMultiName;
			proxyMultiName = nullptr;
		}
		assert(storedmembercount==0 || deletedingarbagecollection);
		assert(storedmembercountstatic==0 || deletedingarbagecollection);
		assert(getRefCount()==1 || deletedingarbagecollection);
		stringId = UINT32_MAX;
		traitsInitialized =false;
		constructIndicator = false;
		constructorCallComplete = false;
		hasAddedProperty=false;
		implEnable = true;
		deletedingarbagecollection=false;
		gccounter.reset();
#ifndef NDEBUG
		//Stuff only used in debugging
		initialized=false;
#endif
		bool dodestruct = true;
		if (objfreelist)
		{
			if (!getCached() && !getConstant())
				dodestruct = !objfreelist->pushObjectToFreeList(this);
			else
				dodestruct = false;
		}
		if (dodestruct)
		{
#ifndef NDEBUG
			if (classdef)
			{
				uint32_t x = objectcounter[classdef];
				x--;
				objectcounter[classdef] = x;
			}
#endif
			finalize();
		}
		return dodestruct;
	}
	void AVM1clearWatcherList();
	void resetGCReachable();
public:
	ASObject(ASWorker* wrk, Class_base* c,SWFOBJECT_TYPE t = T_OBJECT,CLASS_SUBTYPE subtype = SUBTYPE_NOT_SET);
	void serializeDynamicProperties(ByteArray* out, std::map<tiny_string, uint32_t>& stringMap,
				std::map<const ASObject*, uint32_t>& objMap,
				std::map<const Class_base*, uint32_t> traitsMap, ASWorker* wrk, bool usedynamicPropertyWriter=true, bool forSharedObject = false);
#ifndef NDEBUG
	//Stuff only used in debugging
	bool initialized:1;
	static std::map<Class_base*,uint32_t> objectcounter;
	static void dumpObjectCounters(uint32_t threshhold);
#endif
	bool implEnable:1;

	inline Class_base* getClass() const { return classdef; }
	void setClass(Class_base* c);
	void addStoredMember();
	void addStoredMemberStatic() { ++storedmembercountstatic; addStoredMember(); }
	bool isMarkedForGarbageCollection() const { return markedforgarbagecollection; }
	bool removefromGarbageCollection();
	bool addToGarbageCollection();
	void removeStoredMember();
	void removeStoredMemberStatic() { --storedmembercountstatic; removeStoredMember(); }
	bool hasStoredMemberStatic() const { return storedmembercountstatic; }
	uint32_t getStoredMemberStatic() const { return storedmembercountstatic; }
	void resetStoredMemberCount() { storedmembercount=0;}
	void resetStoredMemberCountStatic() { storedmembercountstatic=0;}
	FORCE_INLINE void decRefAndGCCheck()
	{
		if (storedmembercount
			&& getRefCount()==storedmembercount+1
			&& addToGarbageCollection())
			return;
		else
			decRef();
	}
	bool handleGarbageCollection();
	virtual bool countCylicMemberReferences(garbagecollectorstate& gcstate);
	bool countAllCylicMemberReferences(garbagecollectorstate& gcstate);

	ASFUNCTION_ATOM(_constructor);
	// constructor for subclasses that can't be instantiated.
	// Throws ArgumentError.
	ASFUNCTION_ATOM(_constructorNotInstantiatable);
	ASFUNCTION_ATOM(_toString);
	ASFUNCTION_ATOM(_toLocaleString);
	ASFUNCTION_ATOM(hasOwnProperty);
	ASFUNCTION_ATOM(valueOf);
	ASFUNCTION_ATOM(isPrototypeOf);
	ASFUNCTION_ATOM(propertyIsEnumerable);
	ASFUNCTION_ATOM(setPropertyIsEnumerable);
	ASFUNCTION_ATOM(addProperty);
	ASFUNCTION_ATOM(registerClass);
	ASFUNCTION_ATOM(AVM1_IgnoreSetter);
	ASFUNCTION_ATOM(AVM1_watch);
	ASFUNCTION_ATOM(AVM1_unwatch);

	static void s_incRef(ASObject* o)
	{
		o->incRef();
	}
	static void s_decRef(ASObject* o)
	{
		if(o)
			o->decRef();
	}
	static void s_decRef_safe(ASObject* o,ASObject* o2)
	{
		if(o && o!=o2)
			o->decRef();
	}
	/*
	   The finalize function is used only for classes that don't have the reusable flag set and on destruction at application exit
	   It should decRef all referenced objects.
	   It has to reset all data to their default state.
	   The finalize method must be callable multiple time with the same effects (no double frees).
	*/
	inline virtual void finalize() {}
	// use this to mark an ASObject as constant, instead of RefCountable->setConstant()
	// because otherwise it will not be properly deleted on application exit.
	void setRefConstant();

	virtual GET_VARIABLE_RESULT getVariableByMultiname(asAtom& ret, const multiname& name, GET_VARIABLE_OPTION opt, ASWorker* wrk)
	{
		return getVariableByMultinameIntern(ret,name,classdef,opt,wrk);
	}
	virtual GET_VARIABLE_RESULT getVariableByInteger(asAtom& ret, int index, GET_VARIABLE_OPTION opt, ASWorker* wrk)
	{
		return getVariableByIntegerIntern(ret,index,opt,wrk);
	}

	std::pair<asAtom, GET_VARIABLE_RESULT> AVM1searchPrototypeByMultiname
	(
		const multiname& name,
		GET_VARIABLE_OPTION opt,
		ASWorker* wrk,
		bool isSlashPath
	);
	// AVM1 needs to check the "protoype" variable in addition to the normal behaviour
	virtual GET_VARIABLE_RESULT AVM1getVariableByMultiname(asAtom& ret, const multiname& name, GET_VARIABLE_OPTION opt, ASWorker* wrk, bool isSlashPath = true);
	virtual bool AVM1setLocalByMultiname(multiname& name, asAtom& value, CONST_ALLOWED_FLAG allowConst, ASWorker* wrk);
	virtual bool AVM1setVariableByMultiname(multiname& name, asAtom& value, CONST_ALLOWED_FLAG allowConst, ASWorker* wrk);
	bool AVM1checkWatcher(multiname& name, asAtom& value, ASWorker* wrk);
	void AVM1setConstructorFunction(AVM1Function* f)
	{
		avm1ConstructorFunction=f;
	}
	AVM1Function* AVM1getConstructorFunction() const
	{
		return avm1ConstructorFunction;
	}
	virtual bool needsActionScript3() const;
	virtual void setupTag(DictionaryTag* tag) { } // is called if an instance of an inherited class is reused from cache

	/*
	 * Helper method using the get the raw variable struct instead of calling the getter.
	 * It is used by getVariableByMultiname and by early binding code
	 */
	virtual variable *findVariableByMultiname(const multiname& name, Class_base* cls, uint32_t* nsRealID, bool* isborrowed, bool considerdynamic, ASWorker* wrk);
	/*
	 * Gets a variable of this object. It looks through all classes (beginning at cls),
	 * then the prototype chain, and then instance variables.
	 * If the property found is a getter, it is called and its return value returned.
	 */
	GET_VARIABLE_RESULT getVariableByMultinameIntern(asAtom& ret, const multiname& name, Class_base* cls, GET_VARIABLE_OPTION opt,ASWorker* wrk);
	GET_VARIABLE_RESULT getVariableByIntegerIntern(asAtom& ret, int index, GET_VARIABLE_OPTION opt,ASWorker* wrk)
	{
		multiname m(nullptr);
		m.name_type = multiname::NAME_INT;
		m.name_i = index;
		return getVariableByMultiname(ret,m,opt,wrk);
	}
	virtual int32_t getVariableByMultiname_i(const multiname& name, ASWorker* wrk);
	/* Simple getter interface for the common case */
	void getVariableByMultiname(asAtom& ret, const tiny_string& name, std::list<tiny_string> namespaces,ASWorker* wrk);
	/*
	 * Execute a AS method on this object. Returns the value
	 * returned by the function. One reference of each args[i] is
	 * consumed. The method must exist, otherwise a TypeError is
	 * thrown.
	 */
	void executeASMethod(asAtom &ret, const tiny_string& methodName, std::list<tiny_string> namespaces, asAtom *args, uint32_t num_args);
	virtual void setVariableByMultiname_i(multiname &name, int32_t value, ASWorker* wrk);
	/*
	 * If alreadyset is not null, it has to be initialized to false by the caller.
	 * It will be set to true if the old and new value are the same.
	 * In that case the old value will not be decReffed.
	 */
	virtual multiname* setVariableByMultiname(multiname& name, asAtom& o, CONST_ALLOWED_FLAG allowConst, bool* alreadyset, ASWorker* wrk)
	{
		return setVariableByMultiname_intern(name,o,allowConst,classdef,alreadyset,wrk);
	}
	virtual void setVariableByInteger(int index, asAtom& o, CONST_ALLOWED_FLAG allowConst, bool* alreadyset, ASWorker* wrk)
	{
		setVariableByInteger_intern(index,o,allowConst,alreadyset,wrk);
	}
	/*
	 * Sets  variable of this object. It looks through all classes (beginning at cls),
	 * then the prototype chain, and then instance variables.
	 * If the property found is a setter, it is called with the given 'o'.
	 * If no property is found, an instance variable is created.
	 * Setting CONSTANT_TRAIT is only allowed if allowConst is true
	 */
	multiname* setVariableByMultiname_intern(multiname& name, asAtom &o, CONST_ALLOWED_FLAG allowConst, Class_base* cls, bool *alreadyset, ASWorker* wrk);
	void setVariableByInteger_intern(int index, asAtom &o, CONST_ALLOWED_FLAG allowConst, bool* alreadyset, ASWorker* wrk)
	{
		multiname m(nullptr);
		m.name_type = multiname::NAME_INT;
		m.name_i = index;
		m.isInteger=index>=0;
		setVariableByMultiname(m,o,allowConst,alreadyset,wrk);
	}

	// sets dynamic variable without checking for existence
	// use it if it is guarranteed that the variable doesn't exist in this object
	FORCE_INLINE void setDynamicVariableNoCheck(uint32_t nameID, asAtom& o, bool nameIsInteger,bool prepend=false)
	{
		Variables.setDynamicVarNoCheck(nameID,o,nameIsInteger,prepend);
	}
	/*
	 * Called by ABCVm::buildTraits to create DECLARED_TRAIT or CONSTANT_TRAIT and set their type
	 * and by new_catchscopeObject to initialize first slot for exception object
	 */
	void initializeVariableByMultiname(multiname &name, asAtom& o, multiname* typemname,
			ABCContext* context, TRAIT_KIND traitKind, uint32_t slot_id, bool isenumerable);
	virtual bool deleteVariableByMultiname(const multiname& name, ASWorker* wrk)
	{
		return deleteVariableByMultiname_intern(name, wrk);
	}
	bool deleteVariableByMultiname_intern(const multiname& name, ASWorker* wrk);
	void setVariableByQName(const tiny_string& name, const tiny_string& ns, ASObject* o, TRAIT_KIND traitKind, bool isEnumerable = true, uint8_t min_swfversion=0);
	void setVariableByQName(const tiny_string& name, const nsNameAndKind& ns, ASObject* o, TRAIT_KIND traitKind, bool isEnumerable = true, uint8_t min_swfversion=0);
	variable *setVariableByQName(uint32_t nameId, const nsNameAndKind& ns, ASObject* o, TRAIT_KIND traitKind, bool isEnumerable = true, uint8_t min_swfversion=0);
	variable *setVariableAtomByQName(const tiny_string& name, const nsNameAndKind& ns, asAtom o, TRAIT_KIND traitKind, bool isEnumerable = true, uint8_t min_swfversion=0);
	variable *setVariableAtomByQName(uint32_t nameId, const nsNameAndKind& ns, asAtom o, TRAIT_KIND traitKind, bool isEnumerable = true, bool isRefcounted = true, uint8_t min_swfversion=0);
	//NOTE: the isBorrowed flag is used to distinguish methods/setters/getters that are inside a class but on behalf of the instances
	void setDeclaredMethodByQName(const tiny_string& name, const tiny_string& ns, ASObject* o, METHOD_TYPE type, bool isBorrowed, bool isEnumerable = true,uint8_t min_swfversion=0);
	void setDeclaredMethodByQName(const tiny_string& name, const nsNameAndKind& ns, ASObject* o, METHOD_TYPE type, bool isBorrowed, bool isEnumerable = true, uint8_t min_swfversion=0);
	void setDeclaredMethodByQName(uint32_t nameId, const nsNameAndKind& ns, ASObject* o, METHOD_TYPE type, bool isBorrowed, bool isEnumerable = true, uint8_t min_swfversion=0, bool forPrototype=false, bool isFinal=false);
	void setDeclaredMethodAtomByQName(const tiny_string& name, const tiny_string& ns, asAtom o, METHOD_TYPE type, bool isBorrowed, bool isEnumerable = true);
	void setDeclaredMethodAtomByQName(const tiny_string& name, const nsNameAndKind& ns, asAtom o, METHOD_TYPE type, bool isBorrowed, bool isEnumerable = true);
	void setDeclaredMethodAtomByQName(uint32_t nameId, const nsNameAndKind& ns, asAtom f, METHOD_TYPE type, bool isBorrowed, bool isEnumerable = true);
	virtual bool hasPropertyByMultiname(const multiname& name, bool considerDynamic, bool considerPrototype, ASWorker* wrk);
	FORCE_INLINE asAtom getSlot(unsigned int n)
	{
		return Variables.getSlot(n);
	}
	FORCE_INLINE variable* getSlotVar(unsigned int n)
	{
		return Variables.getSlotVar(n);
	}
	FORCE_INLINE asAtom getSlotNoCheck(unsigned int n)
	{
		return Variables.getSlotNoCheck(n);
	}
	FORCE_INLINE TRAIT_KIND getSlotKind(unsigned int n)
	{
		return Variables.getSlotKind(n);
	}
	// return value:
	// TTRUE: slot is updated, no new object created
	// TFALSE: slot is updated, new object was created through coercion
	// TUNDEFINED: slot was already set to new value, no changes necessary
	FORCE_INLINE TRISTATE setSlot(ASWorker* wrk,unsigned int n,asAtom o)
	{
		return Variables.setSlot(wrk,n,o);
	}
	FORCE_INLINE void setSlotNoCoerce(unsigned int n,asAtom o)
	{
		Variables.setSlotNoCoerce(n,o);
	}
	FORCE_INLINE void setSlotFromVariable(unsigned int n,variable* v)
	{
		Variables.setSlotFromVariable(n,v);
	}
	FORCE_INLINE Class_base* getSlotType(unsigned int n,ABCContext* context)
	{
		return Variables.getSlotType(n,context);
	}
	uint32_t findInstanceSlotByMultiname(multiname* name)
	{
		return Variables.findInstanceSlotByMultiname(name,getInstanceWorker());
	}
	unsigned int numSlots() const
	{
		return Variables.slots_vars.size();
	}

	void initSlot(unsigned int n, variable *v);

	void initAdditionalSlots(std::vector<multiname *> &additionalslots);
	virtual void AVM1enumerate(std::stack<asAtom>& stack);
	unsigned int numVariables() const;
	uint32_t getNameAt(int i, bool& nameIsInteger);
	void getValueAt(asAtom &ret, int i);
	inline SWFOBJECT_TYPE getObjectType() const
	{
		return type;
	}
	inline SystemState* getSystemState() const
	{
		assert(sys);
		return sys;
	}
	inline void setSystemState(SystemState* s)
	{
		sys = s;
	}
	inline ASWorker* getInstanceWorker() const
	{
		return worker;
	}
	inline void setWorker(ASWorker* w)
	{
		worker = w;
	}

	/* Implements ECMA's 9.8 ToString operation, but returns the concrete value */
	tiny_string toString();
	tiny_string toLocaleString();
	uint32_t toStringId();
	virtual int32_t toInt();
	virtual int32_t toIntStrict() { return toInt(); }
	virtual uint32_t toUInt();
	virtual int64_t toInt64();
	uint16_t toUInt16();
	/* Implements ECMA's 9.3 ToNumber operation, but returns the concrete value */
	virtual number_t toNumber();
	virtual number_t toNumberForComparison();
	/* Implements ECMA's ToPrimitive (9.1) and [[DefaultValue]] (8.6.2.6) */
	bool toPrimitive(asAtom& ret,bool& isrefcounted, TP_HINT hint = NO_HINT);
	bool isPrimitive() const;
	bool AVM1toPrimitive(asAtom& ret, bool& isrefcounted, bool& fromValueOf, bool fromAVM1Add2);

	static int32_t numberToInt(number_t val)
	{
		double posInt;

		/* step 2 */
		if(std::isnan(val) || std::isinf(val) || val == 0.0)
			return 0;
		/* step 3 */
		posInt = floor(fabs(val));
		/* step 4 */
		if (posInt > 4294967295.0)
			posInt = fmod(posInt, 4294967296.0);
		/* step 5 */
		if (posInt >= 2147483648.0) {
			// follow tamarin
			if(val < 0.0)
				return 0x80000000 - (int32_t)(posInt - 2147483648.0);
			else
				return 0x80000000 + (int32_t)(posInt - 2147483648.0);
		}
		return (int32_t)(val < 0.0 ? -posInt : posInt);
	}

	bool isInitialized() const {return traitsInitialized;}
	virtual bool isConstructed() const;

	asAtom callResolveMethod(const multiname& name, ASWorker* wrk);
	/* helper functions for calling the "valueOf" and
	 * "toString" AS-functions which may be members of this
	 *  object */
	bool has_valueOf();
	void call_valueOf(asAtom &ret);
	bool has_toString();
	void call_toString(asAtom &ret);
	tiny_string call_toJSON(bool &ok, std::vector<ASObject *> &path, asAtom replacer, const tiny_string &spaces, const tiny_string &filter);

	/* Helper function for calling getClass()->getQualifiedClassName() */
	virtual tiny_string getClassName() const;

	ASFUNCTION_ATOM(generator);

	/* helpers for the dynamic property 'prototype' */
	bool hasprop_prototype();
	bool hasprop_proto();
	virtual ASObject* getprop_prototype();
	virtual asAtom getprop_prototypeAtom();
	void setprop_prototype(asAtom& prototype, uint32_t nameID=BUILTIN_STRINGS::PROTOTYPE);

	//Comparison operators
	virtual bool isEqual(ASObject* r);
	virtual bool isEqualStrict(ASObject* r);
	virtual TRISTATE isLess(ASObject* r);
	virtual TRISTATE isLessAtom(asAtom& r);

	static void sinit(Class_base* c);
	static void buildTraits(ASObject* o);

	//Enumeration handling
	virtual uint32_t nextNameIndex(uint32_t cur_index);
	virtual void nextName(asAtom &ret, uint32_t index);
	virtual void nextValue(asAtom &ret, uint32_t index);

	//Called when the object construction is completed. Used by MovieClip implementation
	inline virtual void constructionComplete(bool _explicit = false, bool forInitAction = false)
	{
	}
	// Called before the object's ActionScript constructor is executed. Mainly used by MovieClip, and DisplayObject.
	inline virtual void beforeConstruction(bool _explicit = false)
	{
	}
	//Called after the object Actionscript constructor was executed. Used by MovieClip implementation
	inline virtual void afterConstruction(bool _explicit = false)
	{
	}

	void addOwnedObject(ASObject* obj);
	/**
	  Serialization interface

	  The various maps are used to implement reference type of the AMF3 spec
	*/
	virtual void serialize(ByteArray* out, std::map<tiny_string, uint32_t>& stringMap,
				std::map<const ASObject*, uint32_t>& objMap,
				std::map<const Class_base*, uint32_t>& traitsMap, ASWorker*wrk);

	virtual ASObject *describeType(ASWorker* wrk) const;

	virtual tiny_string toJSON(std::vector<ASObject *> &path, asAtom replacer, const tiny_string &spaces,const tiny_string& filter);
	/* returns true if the current object is of type T */
	template<class T> bool is() const {
		LOG(LOG_INFO,"dynamic cast:"<<this->getClassName());
		return dynamic_cast<const T*>(this);
	}
	/* returns this object casted to the given type.
	 * You have to make sure that it actually is the type (see is<T>() above)
	 */
	template<class T> const T* as() const { return static_cast<const T*>(this); }
	template<class T> T* as() { return static_cast<T*>(this); }

	/* Returns a debug string identifying this object */
	virtual std::string toDebugString() const;

	/* stores proxy namespace settings for internal usage */
	void setProxyProperty(const multiname& name);
	/* applies proxy namespace settings to name for internal usage */
	void applyProxyProperty(multiname &name);

	void dumpVariables();

	inline void setConstructIndicator() { constructIndicator = true; }
	inline void setConstructorCallComplete() { constructorCallComplete = true; }
	inline void setIsInitialized(bool init=true) { traitsInitialized=init; }
	inline bool getConstructIndicator() const { return constructIndicator; }
	inline bool getConstructionComplete() const { return constructorCallComplete; }


	void setIsEnumerable(const multiname& name, bool isEnum);
	void setIsDeletable(const multiname& name, bool isDeletable);
	void setIsReadonly(const multiname &name, bool isReadonly);
	void setIgnoreSWF6(const multiname &name, bool ignoreswf6);
	void setMinSWFVersion(const multiname &name, uint32_t minversion);
	inline void destroyContents()
	{
		Variables.destroyContents();
	}
	// this is called when shutting down the application, removes all pointers to freelist to avoid any caching of ASObjects
	virtual void prepareShutdown();
	CLASS_SUBTYPE getSubtype() const { return subtype;}
	// copies all variables into the target
	// returns false if cloning is not possible
	bool cloneInstance(ASObject* target);

	virtual asAtom getVariableBindingValue(const tiny_string &name);
	virtual void AVM1HandleEvent(EventDispatcher* dispatcher, Event* e) { }
	virtual bool AVM1HandleKeyboardEvent(KeyboardEvent* e);
	virtual bool AVM1HandleKeyPressedEvent(KeyboardEvent* e);
	virtual bool AVM1HandleMouseEvent(EventDispatcher* dispatcher,MouseEvent* e);
	bool AVM1HandleMouseEventStandard(ASObject *dispobj, MouseEvent *e);
	void AVM1HandleSetFocusEvent(ASObject *dispobj, ASObject* oldfocus);
	virtual bool AVM1HandlePressedEvent(ASObject *dispobj, bool fromMouse);
	virtual void AVM1HandleReleasedEvent(ASObject *dispobj, bool fromMouse);
	// updates AVM1 bindings in target for all members of this ASObject
	void AVM1UpdateAllBindings(DisplayObject* target, ASWorker* wrk);
	virtual ASObject* AVM1getClassPrototypeObject() const;

	// copies all dynamic values to the target
	void copyValues(ASObject* target, ASWorker* wrk);
	void copyValuesForPrototype(ASObject* target, ASWorker* wrk);

	virtual asAtom getThisAtom() { return asAtomHandler::fromObject(this); }
	const variables_map* getVariables() const { return &Variables; }

	cyclicmembercount gccounter;
	virtual void gcCounterReset()
	{
		gccounter.reset();
	}
};


FORCE_INLINE TRISTATE variables_map::setSlot(ASWorker* wrk,unsigned int n, asAtom &o)
{
	assert_and_throw(n < slotcount);
	if (!slots_vars[n]->isEqualVar(o))
	{
		slots_vars[n]->setVar(wrk,o);
		return slots_vars[n]->isEqualVar(o) ? TTRUE : TFALSE; // setVar may coerce the object into a new instance, so we need to check if incRef is necessary
	}
	return TUNDEFINED;
}

FORCE_INLINE void variables_map::setSlotNoCoerce(unsigned int n, asAtom o)
{
	assert_and_throw(n < slotcount);
	if (!slots_vars[n]->isEqualVar(o))
		slots_vars[n]->setVarNoCoerce(o);
}
FORCE_INLINE void variables_map::setSlotFromVariable(unsigned int n, variable* v)
{
	assert_and_throw(n < slotcount);
	slots_vars[n]->setVarFromVariable(v);
}
FORCE_INLINE void variables_map::setDynamicVarNoCheck(uint32_t nameID, asAtom& v, bool nameIsInteger, bool prepend)
{
	var_iterator inserted=Variables.insert(Variables.cbegin(),
			make_pair(nameID,variable(DYNAMIC_TRAIT,nsNameAndKind(),nameIsInteger,nameID,this->isStatic)));
	insertVar(&inserted->second,prepend);

	ASObject* o = asAtomHandler::getObject(v);
	if (o)
	{
		o->addStoredMember();
		if (this->isStatic)
			o->storedmembercountstatic++;
	}
	inserted->second.setVarNoCheck(v);
}
FORCE_INLINE void variable::setVarNoCoerce(asAtom &v)
{
	asAtom oldvar = var;
	bool oldisrefcounted = varIsRefCounted;
	setVarNoCheck(v);
	if(oldisrefcounted && asAtomHandler::isObject(oldvar))
	{
		LOG_CALL("remove old var no coerce:"<<asAtomHandler::toDebugString(oldvar));
		if (this->isStatic)
			asAtomHandler::getObjectNoCheck(oldvar)->storedmembercountstatic--;
		asAtomHandler::getObjectNoCheck(oldvar)->removeStoredMember();
	}
	varIsRefCounted = asAtomHandler::isObject(v);
	if(varIsRefCounted)
	{
		asAtomHandler::getObjectNoCheck(v)->incRef();
		asAtomHandler::getObjectNoCheck(v)->addStoredMember();
		if (this->isStatic)
			asAtomHandler::getObjectNoCheck(v)->storedmembercountstatic++;
	}
}

FORCE_INLINE void variable::setVarFromVariable(variable* v)
{
	asAtom oldvar = var;
	var=v->var;
	if(varIsRefCounted && asAtomHandler::isObject(oldvar))
	{
		LOG_CALL("remove old var no coerce:"<<asAtomHandler::toDebugString(oldvar));
		if (this->isStatic)
			asAtomHandler::getObjectNoCheck(oldvar)->storedmembercountstatic--;
		asAtomHandler::getObjectNoCheck(oldvar)->removeStoredMember();
	}
	varIsRefCounted = asAtomHandler::isObject(var);
	if(varIsRefCounted)
	{
		asAtomHandler::getObjectNoCheck(var)->incRef();
		asAtomHandler::getObjectNoCheck(var)->addStoredMember();
		if (this->isStatic)
			asAtomHandler::getObjectNoCheck(var)->storedmembercountstatic++;
	}
}

class Accelerometer;
class Activation_object;
class ApplicationDomain;
class ArgumentError;
class Array;
class ASCondition;
class ASError;
class ASFile;
class ASMutex;
class ASQName;
class ASSocket;
class ASString;
class ASWorker;
class AVM1ColorTransform;
class AVM1Function;
class AVM1LoadVars;
class AVM1LocalConnection;
class AVM1MovieClip;
class AVM1MovieClipLoader;
class AVM1Point;
class AVM1Rectangle;
class AVM1Sound;
class AVM1Super_object;
class AVM1TextField;
class AVM1Transform;
class AVM1XMLDocument;
class AVM1XMLNode;
class BevelFilter;
class Bitmap;
class BitmapData;
class BitmapFilter;
class Boolean;
class BlurFilter;
class ByteArray;
class Camera;
class Catchscope_object;
class Class_inherit;
class ColorTransform;
class ColorMatrixFilter;
class ConvolutionFilter;
class ContentElement;
class Context3D;
class ContextMenu;
class ContextMenuBuiltInItems;
class ContextMenuEvent;
class CubeTexture;
class DatagramSocket;
class Date;
class DefinitionError;
class Dictionary;
class DisplacementFilter;
class DisplayObject;
class DisplayObjectContainer;
class DRMManager;
class DropShadowFilter;
class EastAsianJustifier;
class ElementFormat;
class EvalError;
class Event;
class EventDispatcher;
class ExtensionContext;
class FileMode;
class FileReference;
class FileReferenceList;
class FileStream;
class FocusEvent;
class Function;
class Function_object;
class FontDescription;
class GameInput;
class GameInputDevice;
class GameInputEvent;
class Global;
class GlowFilter;
class GradientGlowFilter;
class GradientBevelFilter;
class GraphicsEndFill;
class GraphicsPath;
class GraphicsSolidFill;
class GroupElement;
class HttpStatusEvent;
class IFunction;
class Integer;
class InteractiveObject;
class IndexBuffer3D;
class InvokeEvent;
class KeyboardEvent;
class LocalConnection;
class Loader;
class LoaderContext;
class LoaderInfo;
class Matrix;
class Matrix3D;
class MessageChannel;
class MorphShape;
class MouseEvent;
class MovieClip;
class Namespace;
class NativeApplication;
class NativeMenu;
class NativeMenuItem;
class NativeProcess;
class NativeWindow;
class NativeWindowBoundsEvent;
class NativeProcessExitEvent;
class NativeWindowDisplayStateEvent;
class NetConnection;
class NetGroup;
class NetStream;
class NetStreamPlayOptions;
class Null;
class Number;
class ObjectConstructor;
class Point;
class PrintJob;
class Program3D;
class ProgressEvent;
class Proxy;
class RangeError;
class Rectangle;
class RectangleTexture;
class ReferenceError;
class RegExp;
class Responder;
class RootMovieClip;
class SampleDataEvent;
class Screen;
class SecurityError;
class ShaderFilter;
class SharedObject;
class Shape;
class SimpleButton;
class Sound;
class SoundChannel;
class SpaceJustifier;
class Sprite;
class StackOverflowError;
class Stage;
class Stage3D;
class StageVideo;
class StatusEvent;
class StaticText;
class StyleSheet;
class SyntaxError;
class Template_base;
class TextBlock;
class TextElement;
class TextField;
class TextFormat;
class TextJustifier;
class TextLine;
class TextLineMetrics;
class Texture;
class TextureBase;
class Timer;
class TimerEvent;
class ThrottleEvent;
class Transform;
class Type;
class TypeError;
class UInteger;
class UncaughtErrorEvents;
class Undefined;
class UninitializedError;
class URIError;
class URLLoader;
class URLRequest;
class URLStream;
class URLVariables;
class Vector;
class Vector3D;
class VerifyError;
class VertexBuffer3D;
class Video;
class VideoTexture;
class WaitableEvent;
class WorkerDomain;
class XML;
class XMLNode;
class XMLDocument;
class XMLList;
class XMLSocket;


// this is used to avoid calls to dynamic_cast when testing for some classes
// keep in mind that when adding a class here you have to take care of the class inheritance and add the new SUBTYPE_ to all apropriate is<> methods
template<> inline bool ASObject::is<Accelerometer>() const { return subtype == SUBTYPE_ACCELEROMETER; }
template<> inline bool ASObject::is<Activation_object>() const { return subtype==SUBTYPE_ACTIVATIONOBJECT; }
template<> inline bool ASObject::is<ApplicationDomain>() const { return subtype==SUBTYPE_APPLICATIONDOMAIN; }
template<> inline bool ASObject::is<ArgumentError>() const { return subtype==SUBTYPE_ARGUMENTERROR; }
template<> inline bool ASObject::is<Array>() const { return type==T_ARRAY; }
template<> inline bool ASObject::is<ASCondition>() const { return subtype==SUBTYPE_CONDITION; }
template<> inline bool ASObject::is<ASError>() const { return subtype==SUBTYPE_ERROR || subtype==SUBTYPE_SECURITYERROR || subtype==SUBTYPE_ARGUMENTERROR || subtype==SUBTYPE_DEFINITIONERROR || subtype==SUBTYPE_EVALERROR || subtype==SUBTYPE_RANGEERROR || subtype==SUBTYPE_REFERENCEERROR || subtype==SUBTYPE_SYNTAXERROR || subtype==SUBTYPE_TYPEERROR || subtype==SUBTYPE_URIERROR || subtype==SUBTYPE_VERIFYERROR || subtype==SUBTYPE_UNINITIALIZEDERROR || subtype==SUBTYPE_STACKOVERFLOWERROR; }
template<> inline bool ASObject::is<ASFile>() const { return subtype==SUBTYPE_FILE; }
template<> inline bool ASObject::is<ASMutex>() const { return subtype==SUBTYPE_MUTEX; }
template<> inline bool ASObject::is<ASObject>() const { return true; }
template<> inline bool ASObject::is<ASQName>() const { return type==T_QNAME; }
template<> inline bool ASObject::is<ASSocket>() const { return subtype==SUBTYPE_SOCKET; }
template<> inline bool ASObject::is<ASString>() const { return type==T_STRING; }
template<> inline bool ASObject::is<ASWorker>() const { return subtype==SUBTYPE_WORKER; }
template<> inline bool ASObject::is<AVM1ColorTransform>() const { return subtype == SUBTYPE_AVM1COLORTRANSFORM; }
template<> inline bool ASObject::is<AVM1Function>() const { return subtype==SUBTYPE_AVM1FUNCTION; }
template<> inline bool ASObject::is<AVM1LoadVars>() const { return subtype == SUBTYPE_AVM1LOADVARS; }
template<> inline bool ASObject::is<AVM1LocalConnection>() const { return subtype==SUBTYPE_AVM1LOCALCONNECTION; }
template<> inline bool ASObject::is<AVM1Movie>() const { return subtype == SUBTYPE_AVM1MOVIE; }
template<> inline bool ASObject::is<AVM1MovieClip>() const { return subtype == SUBTYPE_AVM1MOVIECLIP; }
template<> inline bool ASObject::is<AVM1MovieClipLoader>() const { return subtype == SUBTYPE_AVM1MOVIECLIPLOADER; }
template<> inline bool ASObject::is<AVM1Point>() const { return subtype == SUBTYPE_AVM1POINT; }
template<> inline bool ASObject::is<AVM1Rectangle>() const { return subtype == SUBTYPE_AVM1RECTANGLE; }
template<> inline bool ASObject::is<AVM1Sound>() const { return subtype == SUBTYPE_AVM1SOUND; }
template<> inline bool ASObject::is<AVM1Super_object>() const { return subtype == SUBTYPE_AVM1SUPEROBJECT; }
template<> inline bool ASObject::is<AVM1TextField>() const { return subtype == SUBTYPE_AVM1TEXTFIELD; }
template<> inline bool ASObject::is<AVM1Transform>() const { return subtype == SUBTYPE_AVM1TRANSFORM; }
template<> inline bool ASObject::is<AVM1XMLDocument>() const { return subtype == SUBTYPE_AVM1XMLDOCUMENT; }
template<> inline bool ASObject::is<AVM1XMLNode>() const { return subtype == SUBTYPE_AVM1XMLNODE; }
template<> inline bool ASObject::is<BevelFilter>() const { return subtype==SUBTYPE_BEVELFILTER; }
template<> inline bool ASObject::is<Bitmap>() const { return subtype==SUBTYPE_BITMAP; }
template<> inline bool ASObject::is<BitmapData>() const { return subtype==SUBTYPE_BITMAPDATA; }
template<> inline bool ASObject::is<BitmapFilter>() const { return subtype==SUBTYPE_BITMAPFILTER || subtype==SUBTYPE_GLOWFILTER || subtype==SUBTYPE_DROPSHADOWFILTER || subtype==SUBTYPE_GRADIENTGLOWFILTER || subtype==SUBTYPE_BEVELFILTER || subtype==SUBTYPE_COLORMATRIXFILTER || subtype==SUBTYPE_BLURFILTER || subtype==SUBTYPE_CONVOLUTIONFILTER || subtype==SUBTYPE_DISPLACEMENTFILTER || subtype==SUBTYPE_GRADIENTBEVELFILTER || subtype==SUBTYPE_SHADERFILTER; }
template<> inline bool ASObject::is<Boolean>() const { return type==T_BOOLEAN; }
template<> inline bool ASObject::is<BlurFilter>() const { return subtype==SUBTYPE_BLURFILTER; }
template<> inline bool ASObject::is<ByteArray>() const { return subtype==SUBTYPE_BYTEARRAY; }
template<> inline bool ASObject::is<Camera>() const { return subtype == SUBTYPE_CAMERA; }
template<> inline bool ASObject::is<Catchscope_object>() const { return subtype==SUBTYPE_CATCHSCOPEOBJECT; }
template<> inline bool ASObject::is<Class_base>() const { return type==T_CLASS; }
template<> inline bool ASObject::is<Class_inherit>() const { return subtype==SUBTYPE_INHERIT; }
template<> inline bool ASObject::is<ColorTransform>() const
{
	return subtype == SUBTYPE_COLORTRANSFORM
		   || subtype == SUBTYPE_AVM1COLORTRANSFORM;
}
template<> inline bool ASObject::is<ColorMatrixFilter>() const { return subtype==SUBTYPE_COLORMATRIXFILTER; }
template<> inline bool ASObject::is<ContentElement>() const
{
	return subtype == SUBTYPE_CONTENTELEMENT
		   || subtype == SUBTYPE_TEXTELEMENT
		   || subtype == SUBTYPE_GROUPELEMENT
		;
}
template<> inline bool ASObject::is<Context3D>() const { return subtype==SUBTYPE_CONTEXT3D; }
template<> inline bool ASObject::is<ContextMenu>() const { return subtype==SUBTYPE_CONTEXTMENU; }
template<> inline bool ASObject::is<ContextMenuBuiltInItems>() const { return subtype==SUBTYPE_CONTEXTMENUBUILTINITEMS; }
template<> inline bool ASObject::is<ContextMenuEvent>() const { return subtype==SUBTYPE_CONTEXTMENUEVENT; }
template<> inline bool ASObject::is<ConvolutionFilter>() const { return subtype==SUBTYPE_CONVOLUTIONFILTER; }
template<> inline bool ASObject::is<CubeTexture>() const { return subtype==SUBTYPE_CUBETEXTURE; }
template<> inline bool ASObject::is<Date>() const { return subtype==SUBTYPE_DATE; }
template<> inline bool ASObject::is<DatagramSocket>() const { return subtype==SUBTYPE_DATAGRAMSOCKET; }
template<> inline bool ASObject::is<DefinitionError>() const { return subtype==SUBTYPE_DEFINITIONERROR; }
template<> inline bool ASObject::is<Dictionary>() const { return subtype==SUBTYPE_DICTIONARY; }
template<> inline bool ASObject::is<DisplacementFilter>() const { return subtype==SUBTYPE_DISPLACEMENTFILTER; }
template<> inline bool ASObject::is<DisplayObject>() const
{
	return subtype == SUBTYPE_DISPLAYOBJECT
		   || subtype == SUBTYPE_INTERACTIVE_OBJECT
		   || subtype == SUBTYPE_TEXTFIELD
		   || subtype == SUBTYPE_BITMAP
		   || subtype == SUBTYPE_DISPLAYOBJECTCONTAINER
		   || subtype == SUBTYPE_STAGE
		   || subtype == SUBTYPE_ROOTMOVIECLIP
		   || subtype == SUBTYPE_SPRITE
		   || subtype == SUBTYPE_MOVIECLIP
		   || subtype == SUBTYPE_TEXTLINE
		   || subtype == SUBTYPE_VIDEO
		   || subtype == SUBTYPE_SIMPLEBUTTON
		   || subtype == SUBTYPE_SHAPE
		   || subtype == SUBTYPE_MORPHSHAPE
		   || subtype == SUBTYPE_LOADER
		   || subtype == SUBTYPE_AVM1MOVIECLIP
		   || subtype == SUBTYPE_AVM1MOVIE
		   || subtype == SUBTYPE_STATICTEXT
		   || subtype == SUBTYPE_AVM1TEXTFIELD
		;
}
template<> inline bool ASObject::is<DisplayObjectContainer>() const { return subtype==SUBTYPE_DISPLAYOBJECTCONTAINER || subtype==SUBTYPE_STAGE || subtype==SUBTYPE_ROOTMOVIECLIP || subtype==SUBTYPE_SPRITE || subtype == SUBTYPE_MOVIECLIP || subtype == SUBTYPE_TEXTLINE || subtype == SUBTYPE_SIMPLEBUTTON || subtype==SUBTYPE_LOADER || subtype == SUBTYPE_AVM1MOVIECLIP || subtype == SUBTYPE_AVM1MOVIE; }
template<> inline bool ASObject::is<DRMManager>() const { return subtype == SUBTYPE_DRMMANAGER; }
template<> inline bool ASObject::is<DropShadowFilter>() const { return subtype==SUBTYPE_DROPSHADOWFILTER; }
template<> inline bool ASObject::is<EastAsianJustifier>() const { return subtype==SUBTYPE_EASTASIANJUSTIFIER; }
template<> inline bool ASObject::is<ElementFormat>() const { return subtype==SUBTYPE_ELEMENTFORMAT; }
template<> inline bool ASObject::is<EvalError>() const { return subtype==SUBTYPE_EVALERROR; }
template<> inline bool ASObject::is<Event>() const
{
	return subtype == SUBTYPE_EVENT
			|| subtype == SUBTYPE_WAITABLE_EVENT
			|| subtype == SUBTYPE_PROGRESSEVENT
			|| subtype == SUBTYPE_KEYBOARD_EVENT
			|| subtype == SUBTYPE_MOUSE_EVENT
			|| subtype == SUBTYPE_SAMPLEDATA_EVENT
			|| subtype == SUBTYPE_THROTTLE_EVENT
			|| subtype == SUBTYPE_CONTEXTMENUEVENT
			|| subtype == SUBTYPE_GAMEINPUTEVENT
			|| subtype == SUBTYPE_NATIVEWINDOWBOUNDSEVENT
			|| subtype == SUBTYPE_NATIVEPROCESSEXITEVENT
			|| subtype == SUBTYPE_NATIVEWINDOWDISPLAYSTATEEVENT
			|| subtype == SUBTYPE_FOCUSEVENT
			|| subtype == SUBTYPE_HTTPSTATUSEVENT
			|| subtype == SUBTYPE_STATUSEVENT
			|| subtype == SUBTYPE_TIMEREVENT
			|| subtype == SUBTYPE_INVOKEEVENT
		;
}
template<> inline bool ASObject::is<EventDispatcher>() const
{
	return subtype == SUBTYPE_EVENTDISPATCHER
		   || subtype == SUBTYPE_ACCELEROMETER
		   || subtype == SUBTYPE_SOCKET
		   || subtype == SUBTYPE_WORKER
		   || subtype == SUBTYPE_CAMERA
		   || subtype == SUBTYPE_CONTEXT3D
		   || subtype == SUBTYPE_CONTEXTMENU
		   || subtype == SUBTYPE_DATAGRAMSOCKET
		   || subtype == SUBTYPE_DISPLAYOBJECT
		   || subtype == SUBTYPE_INTERACTIVE_OBJECT
		   || subtype == SUBTYPE_TEXTFIELD
		   || subtype == SUBTYPE_BITMAP
		   || subtype == SUBTYPE_DISPLAYOBJECTCONTAINER
		   || subtype == SUBTYPE_STAGE
		   || subtype == SUBTYPE_ROOTMOVIECLIP
		   || subtype == SUBTYPE_SPRITE
		   || subtype == SUBTYPE_MOVIECLIP
		   || subtype == SUBTYPE_TEXTLINE
		   || subtype == SUBTYPE_VIDEO
		   || subtype == SUBTYPE_SIMPLEBUTTON
		   || subtype == SUBTYPE_SHAPE
		   || subtype == SUBTYPE_MORPHSHAPE
		   || subtype == SUBTYPE_LOADER
		   || subtype == SUBTYPE_AVM1MOVIECLIP
		   || subtype == SUBTYPE_AVM1MOVIE
		   || subtype == SUBTYPE_STATICTEXT
		   || subtype == SUBTYPE_AVM1TEXTFIELD
		   || subtype == SUBTYPE_DRMMANAGER
		   || subtype == SUBTYPE_EXTENSIONCONTEXT
		   || subtype == SUBTYPE_FILE
		   || subtype == SUBTYPE_FILEREFERENCE
		   || subtype == SUBTYPE_FILEREFERENCELIST
		   || subtype == SUBTYPE_FILESTREAM
		   || subtype == SUBTYPE_GAMEINPUT
		   || subtype == SUBTYPE_LOADERINFO
		   || subtype == SUBTYPE_LOCALCONNECTION
		   || subtype == SUBTYPE_AVM1LOCALCONNECTION
		   || subtype == SUBTYPE_MESSAGECHANNEL
		   || subtype == SUBTYPE_NATIVEAPPLICATION
		   || subtype == SUBTYPE_NATIVEMENUITEM
		   || subtype == SUBTYPE_NATIVEPROCESS
		   || subtype == SUBTYPE_NATIVEWINDOW
		   || subtype == SUBTYPE_NETCONNECTION
		   || subtype == SUBTYPE_NETGROUP
		   || subtype == SUBTYPE_NETSTREAM
		   || subtype == SUBTYPE_NETSTREAMPLAYOPTIONS
		   || subtype == SUBTYPE_PRINTJOB
		   || subtype == SUBTYPE_SCREEN
		   || subtype == SUBTYPE_SHAREDOBJECT
		   || subtype == SUBTYPE_SOUND
		   || subtype == SUBTYPE_AVM1SOUND
		   || subtype == SUBTYPE_SOUNDCHANNEL
		   || subtype == SUBTYPE_STAGE3D
		   || subtype == SUBTYPE_STAGEVIDEO
		   || subtype == SUBTYPE_STYLESHEET
		   || subtype == SUBTYPE_TEXTUREBASE
		   || subtype == SUBTYPE_TEXTURE
		   || subtype == SUBTYPE_CUBETEXTURE
		   || subtype == SUBTYPE_RECTANGLETEXTURE
		   || subtype == SUBTYPE_TEXTURE
		   || subtype == SUBTYPE_VIDEOTEXTURE
		   || subtype == SUBTYPE_TIMER
		   || subtype == SUBTYPE_UNCAUGHTERROREVENTS
		   || subtype == SUBTYPE_URLLOADER
		   || subtype == SUBTYPE_URLSTREAM
		   || subtype == SUBTYPE_XMLSOCKET
		   || subtype == SUBTYPE_NATIVEMENU
		;
}
template<> inline bool ASObject::is<ExtensionContext>() const { return subtype==SUBTYPE_EXTENSIONCONTEXT; }
template<> inline bool ASObject::is<FontDescription>() const { return subtype==SUBTYPE_FONTDESCRIPTION; }
template<> inline bool ASObject::is<FileMode>() const { return subtype==SUBTYPE_FILEMODE; }
template<> inline bool ASObject::is<FileReference>() const { return subtype==SUBTYPE_FILE||subtype==SUBTYPE_FILEREFERENCE; }
template<> inline bool ASObject::is<FileReferenceList>() const { return subtype==SUBTYPE_FILEREFERENCELIST; }
template<> inline bool ASObject::is<FileStream>() const { return subtype==SUBTYPE_FILESTREAM; }
template<> inline bool ASObject::is<FocusEvent>() const { return subtype==SUBTYPE_FOCUSEVENT; }
template<> inline bool ASObject::is<Function_object>() const { return subtype==SUBTYPE_FUNCTIONOBJECT; }
template<> inline bool ASObject::is<Function>() const { return subtype==SUBTYPE_FUNCTION; }
template<> inline bool ASObject::is<GameInput>() const { return subtype == SUBTYPE_GAMEINPUT; }
template<> inline bool ASObject::is<GameInputDevice>() const { return subtype==SUBTYPE_GAMEINPUTDEVICE; }
template<> inline bool ASObject::is<GameInputEvent>() const { return subtype==SUBTYPE_GAMEINPUTEVENT; }
template<> inline bool ASObject::is<Global>() const { return subtype==SUBTYPE_GLOBAL; }
template<> inline bool ASObject::is<GlowFilter>() const { return subtype==SUBTYPE_GLOWFILTER; }
template<> inline bool ASObject::is<GradientGlowFilter>() const { return subtype==SUBTYPE_GRADIENTGLOWFILTER; }
template<> inline bool ASObject::is<GradientBevelFilter>() const { return subtype==SUBTYPE_GRADIENTBEVELFILTER; }
template<> inline bool ASObject::is<GraphicsEndFill>() const { return subtype==SUBTYPE_GRAPHICSENDFILL; }
template<> inline bool ASObject::is<GraphicsPath>() const { return subtype==SUBTYPE_GRAPHICSPATH; }
template<> inline bool ASObject::is<GraphicsSolidFill>() const { return subtype==SUBTYPE_GRAPHICSSOLIDFILL; }
template<> inline bool ASObject::is<GroupElement>() const { return subtype == SUBTYPE_GROUPELEMENT; }
template<> inline bool ASObject::is<HttpStatusEvent>() const { return subtype==SUBTYPE_HTTPSTATUSEVENT; }
template<> inline bool ASObject::is<IFunction>() const { return type==T_FUNCTION; }
template<> inline bool ASObject::is<IndexBuffer3D>() const { return subtype==SUBTYPE_INDEXBUFFER3D; }
template<> inline bool ASObject::is<Integer>() const { return type==T_INTEGER; }
template<> inline bool ASObject::is<InteractiveObject>() const
{
	return subtype==SUBTYPE_INTERACTIVE_OBJECT
		   || subtype == SUBTYPE_TEXTFIELD
		   || subtype == SUBTYPE_TEXTLINE
		   || subtype == SUBTYPE_DISPLAYOBJECTCONTAINER
		   || subtype == SUBTYPE_STAGE
		   || subtype == SUBTYPE_ROOTMOVIECLIP
		   || subtype == SUBTYPE_SPRITE
		   || subtype == SUBTYPE_MOVIECLIP
		   || subtype == SUBTYPE_SIMPLEBUTTON
		   || subtype == SUBTYPE_LOADER
		   || subtype == SUBTYPE_AVM1MOVIECLIP
		   || subtype == SUBTYPE_AVM1MOVIE
		   || subtype == SUBTYPE_AVM1TEXTFIELD
		;
}
template<> inline bool ASObject::is<InvokeEvent>() const { return subtype==SUBTYPE_INVOKEEVENT; }
template<> inline bool ASObject::is<KeyboardEvent>() const { return subtype==SUBTYPE_KEYBOARD_EVENT; }
template<> inline bool ASObject::is<LocalConnection>() const { return subtype==SUBTYPE_LOCALCONNECTION || subtype==SUBTYPE_AVM1LOCALCONNECTION; }
template<> inline bool ASObject::is<Loader>() const { return subtype==SUBTYPE_LOADER; }
template<> inline bool ASObject::is<LoaderContext>() const { return subtype==SUBTYPE_LOADERCONTEXT; }
template<> inline bool ASObject::is<LoaderInfo>() const { return subtype==SUBTYPE_LOADERINFO; }
template<> inline bool ASObject::is<Matrix>() const { return subtype==SUBTYPE_MATRIX; }
template<> inline bool ASObject::is<Matrix3D>() const { return subtype==SUBTYPE_MATRIX3D; }
template<> inline bool ASObject::is<MessageChannel>() const { return subtype==SUBTYPE_MESSAGECHANNEL; }
template<> inline bool ASObject::is<MorphShape>() const { return subtype==SUBTYPE_MORPHSHAPE; }
template<> inline bool ASObject::is<MouseEvent>() const { return subtype==SUBTYPE_MOUSE_EVENT; }
template<> inline bool ASObject::is<MovieClip>() const { return subtype==SUBTYPE_ROOTMOVIECLIP || subtype == SUBTYPE_MOVIECLIP || subtype == SUBTYPE_AVM1MOVIECLIP; }
template<> inline bool ASObject::is<Null>() const { return type==T_NULL; }
template<> inline bool ASObject::is<Namespace>() const { return type==T_NAMESPACE; }
template<> inline bool ASObject::is<NativeApplication>() const { return subtype == SUBTYPE_NATIVEAPPLICATION; }
template<> inline bool ASObject::is<NativeMenu>() const { return subtype == SUBTYPE_NATIVEMENU; }
template<> inline bool ASObject::is<NativeMenuItem>() const { return subtype == SUBTYPE_NATIVEMENUITEM; }
template<> inline bool ASObject::is<NativeProcess>() const { return subtype == SUBTYPE_NATIVEPROCESS; }
template<> inline bool ASObject::is<NativeWindow>() const { return subtype==SUBTYPE_NATIVEWINDOW; }
template<> inline bool ASObject::is<NativeWindowBoundsEvent>() const { return subtype==SUBTYPE_NATIVEWINDOWBOUNDSEVENT; }
template<> inline bool ASObject::is<NativeProcessExitEvent>() const { return subtype==SUBTYPE_NATIVEPROCESSEXITEVENT; }
template<> inline bool ASObject::is<NativeWindowDisplayStateEvent>() const { return subtype==SUBTYPE_NATIVEWINDOWDISPLAYSTATEEVENT; }
template<> inline bool ASObject::is<NetConnection>() const { return subtype == SUBTYPE_NETCONNECTION; }
template<> inline bool ASObject::is<NetGroup>() const { return subtype == SUBTYPE_NETGROUP; }
template<> inline bool ASObject::is<NetStream>() const { return subtype==SUBTYPE_NETSTREAM; }
template<> inline bool ASObject::is<NetStreamPlayOptions>() const { return subtype == SUBTYPE_NETSTREAMPLAYOPTIONS; }
template<> inline bool ASObject::is<Number>() const { return type==T_NUMBER; }
template<> inline bool ASObject::is<ObjectConstructor>() const { return subtype==SUBTYPE_OBJECTCONSTRUCTOR; }
template<> inline bool ASObject::is<Point>() const { return subtype==SUBTYPE_POINT || subtype==SUBTYPE_AVM1POINT; }
template<> inline bool ASObject::is<PrintJob>() const { return subtype == SUBTYPE_PRINTJOB; }
template<> inline bool ASObject::is<Program3D>() const { return subtype==SUBTYPE_PROGRAM3D; }
template<> inline bool ASObject::is<ProgressEvent>() const { return subtype==SUBTYPE_PROGRESSEVENT; }
template<> inline bool ASObject::is<Proxy>() const { return subtype==SUBTYPE_PROXY; }
template<> inline bool ASObject::is<RangeError>() const { return subtype==SUBTYPE_RANGEERROR; }
template<> inline bool ASObject::is<Rectangle>() const { return subtype==SUBTYPE_RECTANGLE || subtype==SUBTYPE_AVM1RECTANGLE; }
template<> inline bool ASObject::is<RectangleTexture>() const { return subtype==SUBTYPE_RECTANGLETEXTURE; }
template<> inline bool ASObject::is<ReferenceError>() const { return subtype==SUBTYPE_REFERENCEERROR; }
template<> inline bool ASObject::is<RegExp>() const { return subtype==SUBTYPE_REGEXP; }
template<> inline bool ASObject::is<Responder>() const { return subtype==SUBTYPE_RESPONDER; }
template<> inline bool ASObject::is<RootMovieClip>() const { return subtype==SUBTYPE_ROOTMOVIECLIP; }
template<> inline bool ASObject::is<SampleDataEvent>() const { return subtype==SUBTYPE_SAMPLEDATA_EVENT; }
template<> inline bool ASObject::is<Screen>() const { return subtype==SUBTYPE_SCREEN; }
template<> inline bool ASObject::is<ShaderFilter>() const { return subtype==SUBTYPE_SHADERFILTER; }
template<> inline bool ASObject::is<SecurityError>() const { return subtype==SUBTYPE_SECURITYERROR; }
template<> inline bool ASObject::is<Shape>() const { return subtype==SUBTYPE_SHAPE; }
template<> inline bool ASObject::is<SharedObject>() const { return subtype==SUBTYPE_SHAREDOBJECT; }
template<> inline bool ASObject::is<SimpleButton>() const { return subtype==SUBTYPE_SIMPLEBUTTON; }
template<> inline bool ASObject::is<Sound>() const { return subtype==SUBTYPE_SOUND || subtype == SUBTYPE_AVM1SOUND; }
template<> inline bool ASObject::is<SoundChannel>() const { return subtype==SUBTYPE_SOUNDCHANNEL; }
template<> inline bool ASObject::is<SoundTransform>() const { return subtype==SUBTYPE_SOUNDTRANSFORM; }
template<> inline bool ASObject::is<SpaceJustifier>() const { return subtype==SUBTYPE_SPACEJUSTIFIER; }
template<> inline bool ASObject::is<Sprite>() const { return subtype==SUBTYPE_SPRITE || subtype==SUBTYPE_ROOTMOVIECLIP || subtype == SUBTYPE_MOVIECLIP || subtype == SUBTYPE_AVM1MOVIECLIP; }
template<> inline bool ASObject::is<StackOverflowError>() const { return subtype==SUBTYPE_STACKOVERFLOWERROR; }
template<> inline bool ASObject::is<Stage>() const { return subtype==SUBTYPE_STAGE; }
template<> inline bool ASObject::is<Stage3D>() const { return subtype==SUBTYPE_STAGE3D; }
template<> inline bool ASObject::is<StageVideo>() const { return subtype == SUBTYPE_STAGEVIDEO; }
template<> inline bool ASObject::is<StaticText>() const { return subtype==SUBTYPE_STATICTEXT; }
template<> inline bool ASObject::is<StatusEvent>() const { return subtype==SUBTYPE_STATUSEVENT; }
template<> inline bool ASObject::is<StyleSheet>() const { return subtype == SUBTYPE_STYLESHEET; }
template<> inline bool ASObject::is<SyntaxError>() const { return subtype==SUBTYPE_SYNTAXERROR; }
template<> inline bool ASObject::is<SyntheticFunction>() const { return subtype==SUBTYPE_SYNTHETICFUNCTION; }
template<> inline bool ASObject::is<Template_base>() const { return type==T_TEMPLATE; }
template<> inline bool ASObject::is<TextBlock>() const { return subtype==SUBTYPE_TEXTBLOCK; }
template<> inline bool ASObject::is<TextElement>() const { return subtype==SUBTYPE_TEXTELEMENT; }
template<> inline bool ASObject::is<TextField>() const { return subtype==SUBTYPE_TEXTFIELD || subtype == SUBTYPE_AVM1TEXTFIELD; }
template<> inline bool ASObject::is<TextFormat>() const { return subtype==SUBTYPE_TEXTFORMAT; }
template<> inline bool ASObject::is<TextJustifier>() const { return subtype==SUBTYPE_TEXTJUSTIFIER || subtype==SUBTYPE_SPACEJUSTIFIER || subtype==SUBTYPE_EASTASIANJUSTIFIER; }
template<> inline bool ASObject::is<TextLine>() const { return subtype==SUBTYPE_TEXTLINE; }
template<> inline bool ASObject::is<TextLineMetrics>() const { return subtype==SUBTYPE_TEXTLINEMETRICS; }
template<> inline bool ASObject::is<Texture>() const { return subtype==SUBTYPE_TEXTURE; }
template<> inline bool ASObject::is<TextureBase>() const { return subtype==SUBTYPE_TEXTUREBASE || subtype==SUBTYPE_TEXTURE || subtype==SUBTYPE_CUBETEXTURE || subtype==SUBTYPE_RECTANGLETEXTURE || subtype==SUBTYPE_TEXTURE || subtype==SUBTYPE_VIDEOTEXTURE; }
template<> inline bool ASObject::is<Timer>() const { return subtype==SUBTYPE_TIMER; }
template<> inline bool ASObject::is<TimerEvent>() const { return subtype==SUBTYPE_TIMEREVENT; }
template<> inline bool ASObject::is<ThrottleEvent>() const { return subtype==SUBTYPE_THROTTLE_EVENT; }
template<> inline bool ASObject::is<Transform>() const
{
	return subtype == SUBTYPE_TRANSFORM
		   || subtype == SUBTYPE_AVM1TRANSFORM;
}
template<> inline bool ASObject::is<Type>() const { return type==T_CLASS; }
template<> inline bool ASObject::is<TypeError>() const { return subtype==SUBTYPE_TYPEERROR; }
template<> inline bool ASObject::is<UInteger>() const { return type==T_UINTEGER; }
template<> inline bool ASObject::is<UncaughtErrorEvents>() const { return subtype == SUBTYPE_UNCAUGHTERROREVENTS; }
template<> inline bool ASObject::is<Undefined>() const { return type==T_UNDEFINED; }
template<> inline bool ASObject::is<UninitializedError>() const { return subtype == SUBTYPE_UNINITIALIZEDERROR; }
template<> inline bool ASObject::is<URIError>() const { return subtype == SUBTYPE_URIERROR; }
template<> inline bool ASObject::is<URLLoader>() const { return subtype == SUBTYPE_URLLOADER; }
template<> inline bool ASObject::is<URLRequest>() const { return subtype == SUBTYPE_URLREQUEST; }
template<> inline bool ASObject::is<URLStream>() const { return subtype == SUBTYPE_URLSTREAM; }
template<> inline bool ASObject::is<URLVariables>() const { return subtype == SUBTYPE_URLVARIABLES || subtype == SUBTYPE_AVM1LOADVARS; }
template<> inline bool ASObject::is<Vector>() const { return subtype==SUBTYPE_VECTOR; }
template<> inline bool ASObject::is<Vector3D>() const { return subtype==SUBTYPE_VECTOR3D; }
template<> inline bool ASObject::is<VerifyError>() const { return subtype==SUBTYPE_VERIFYERROR; }
template<> inline bool ASObject::is<VertexBuffer3D>() const { return subtype==SUBTYPE_VERTEXBUFFER3D; }
template<> inline bool ASObject::is<Video>() const { return subtype==SUBTYPE_VIDEO; }
template<> inline bool ASObject::is<VideoTexture>() const { return subtype==SUBTYPE_VIDEOTEXTURE; }
template<> inline bool ASObject::is<WaitableEvent>() const { return subtype==SUBTYPE_WAITABLE_EVENT; }
template<> inline bool ASObject::is<WorkerDomain>() const { return subtype==SUBTYPE_WORKERDOMAIN; }
template<> inline bool ASObject::is<XML>() const { return subtype==SUBTYPE_XML; }
template<> inline bool ASObject::is<XMLDocument>() const { return subtype==SUBTYPE_XMLDOCUMENT || subtype == SUBTYPE_AVM1XMLDOCUMENT; }
template<> inline bool ASObject::is<XMLNode>() const { return subtype==SUBTYPE_XMLNODE || subtype==SUBTYPE_XMLDOCUMENT || subtype == SUBTYPE_AVM1XMLDOCUMENT || subtype == SUBTYPE_AVM1XMLNODE; }
template<> inline bool ASObject::is<XMLList>() const { return subtype==SUBTYPE_XMLLIST; }
template<> inline bool ASObject::is<XMLSocket>() const { return subtype == SUBTYPE_XMLSOCKET; }



template<class T> inline bool asAtomHandler::is(const asAtom& a) {
	return isObject(a) ? getObjectNoCheck(a)->is<T>() : false;
}
template<> inline bool asAtomHandler::is<asAtom>(const asAtom& a) { return true; }
template<> inline bool asAtomHandler::is<ASObject>(const asAtom& a) { return true; }
template<> inline bool asAtomHandler::is<ASString>(const asAtom& a) { return isStringID(a) || isString(a); }
template<> inline bool asAtomHandler::is<Boolean>(const asAtom& a) { return isBool(a); }
template<> inline bool asAtomHandler::is<Integer>(const asAtom& a) { return isInteger(a); }
template<> inline bool asAtomHandler::is<Null>(const asAtom& a) { return isNull(a); }
template<> inline bool asAtomHandler::is<Number>(const asAtom& a) { return isNumber(a); }
template<> inline bool asAtomHandler::is<UInteger>(const asAtom& a) { return isUInteger(a); }
template<> inline bool asAtomHandler::is<Undefined>(const asAtom& a) { return isUndefined(a); }

FORCE_INLINE int32_t asAtomHandler::toInt(const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(getWorker(),a.uintval & ATOMTYPE_32BIT_BITS);
					int32_t ret = s->toInt();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) && (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_NUMBERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toInt();
		default: // double
			return ASObject::numberToInt(a.dval);
	}
}
FORCE_INLINE int32_t asAtomHandler::toIntStrict(ASWorker *wrk, const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(wrk,a.uintval & ATOMTYPE_32BIT_BITS);
					int32_t ret = s->toIntStrict();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) && (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_NUMBERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toIntStrict();
		default: // double
			return ASObject::numberToInt(a.dval);
	}
}
FORCE_INLINE number_t asAtomHandler::getNumber(ASWorker* wrk, const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(wrk,a.uintval & ATOMTYPE_32BIT_BITS);
					number_t ret = s->toNumber();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) ?
							   ((a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0) :
							   (a.uintval&ATOMTYPE_UNDEFINED_BIT) ? numeric_limits<double>::quiet_NaN() : 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_NUMBERPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toNumber();
		default: // double
			return a.dval;
	}
}

FORCE_INLINE number_t asAtomHandler::toNumber(const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(getWorker(),a.uintval & ATOMTYPE_32BIT_BITS);
					number_t ret = s->toNumber();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) ?
							   ((a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0) :
							   (a.uintval&ATOMTYPE_UNDEFINED_BIT) ? numeric_limits<double>::quiet_NaN() : 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_NUMBERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toNumber();
		default: // double
			return a.dval;
	}
}
inline number_t asAtomHandler::AVM1toNumber(const asAtom& a, uint32_t swfversion, bool primitiveHint)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch(a.uintval&ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_BOOL_BIT:
					return (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
				// NOTE: `undefined` in SWF 6, and lower gets converted
				// to 0.
				case ATOMTYPE_UNDEFINED_BIT:
				case ATOMTYPE_NULL_BIT:
					return swfversion > 6 && swfversion != UINT8_MAX ? numeric_limits<double>::quiet_NaN() : 0;
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(getWorker(),a.uintval & ATOMTYPE_32BIT_BITS);
					number_t ret = s->toNumber();
					s->decRef();
					return ret;
				}
				default:
					assert(false);
					return 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_NUMBERPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toNumber();
		case ATOM_OBJECTPTR:
		{
			assert(getObject(a));
			if (primitiveHint)
				return std::numeric_limits<double>::quiet_NaN();
			asAtom atom = a;
			bool isRefCounted = false;

			AVM1toPrimitive(atom, getWorker(), isRefCounted, NUMBER_HINT);
			auto ret = AVM1toNumber(atom, swfversion, true);

			if (isRefCounted)
				ASATOM_DECREF(atom);
			return ret;
		}
		default: // double
			return a.dval;
	}
}
FORCE_INLINE bool asAtomHandler::AVM1toBool(asAtom& a, ASWorker* wrk, uint32_t swfversion)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_NUMBERPTR:
		{
			number_t r = toNumber(a) ;
			return !std::isnan(r) && r!= 0.0 ;
		}
		case ATOM_STRINGPTR:
			if (swfversion <7)
			{
				number_t r = toNumber(a) ;
				return r!=0.0 && !std::isnan(r);
			}
			else
				return !toString(a,wrk).empty();
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					if (swfversion <7)
					{
						number_t r = toNumber(a) ;
						return r!=0.0 && !std::isnan(r);
					}
					else
						return getStringId(a) != BUILTIN_STRINGS::EMPTY;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) && (a.uintval&ATOMTYPE_BOOL_VALUE_BIT);
			}
		}
		case ATOM_U_INTEGERPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toInt();
		case ATOM_OBJECTPTR:
			return true;
		default: // double
			return a.dval!=0.0 && !std::isnan(a.dval);
	}
}

FORCE_INLINE int64_t asAtomHandler::toInt64(const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return int32_t(a.uintval & ATOMTYPE_32BIT_BITS);
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(getWorker(),a.uintval & ATOMTYPE_32BIT_BITS);
					int64_t ret = s->toInt64();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) && (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_NUMBERPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toInt64();
		default: // double
			if(std::isnan(a.dval) || std::isinf(a.dval))
				return INT64_MAX;
			return (int64_t)a.dval;
	}
}
FORCE_INLINE uint32_t asAtomHandler::toUInt(const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(getWorker(),a.uintval & ATOMTYPE_32BIT_BITS);
					uint32_t ret = s->toUInt();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) && (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
			}
		}
		case ATOM_STRINGPTR:
		case ATOM_NUMBERPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toUInt();
		default: // double
			return ASObject::numberToInt(a.dval);
	}
}

FORCE_INLINE uint32_t asAtomHandler::getUInt(ASWorker* wrk, asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_UINTEGER:
			return a.uintval & ATOMTYPE_32BIT_BITS;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval & ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(wrk,a.uintval & ATOMTYPE_32BIT_BITS);
					uint32_t ret = s->toUInt();
					s->decRef();
					return ret;
				}
				default:
					return (a.uintval&ATOMTYPE_BOOL_BIT) && (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
			}
		}
		case ATOM_NUMBERPTR:
		case ATOM_STRINGPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			return getObjectNoCheck(a)->toUInt();
		default: // double
			return ASObject::numberToInt(a.dval);;
	}
}

FORCE_INLINE void asAtomHandler::applyProxyProperty(asAtom& a,SystemState* sys,multiname &name)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
		case ATOM_UINTEGER:
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		case ATOM_NUMBERPTR:
		case ATOM_U_INTEGERPTR:
		case ATOM_STRINGPTR:
			break;
		case ATOM_OBJECTPTR:
			assert(getObject(a));
			getObjectNoCheck(a)->applyProxyProperty(name);
			break;
		default:
			break;
	}
}

FORCE_INLINE bool asAtomHandler::isEqualStrict(asAtom& a, ASWorker* wrk, asAtom &v2)
{
	if(getObjectType(a)!=getObjectType(v2))
	{
		//Type conversions are ok only for numeric types
		switch(a.uintval & ATOMTYPE_TYPE_BITS)
		{
			case ATOM_NUMBERPTR:
			case ATOM_INTEGER:
			case ATOM_UINTEGER:
			case ATOM_U_INTEGERPTR:
				break;
			case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
			{
				switch (v2.uintval&ATOMTYPE_BIT_FLAGS)
				{
					case ATOMTYPE_NULL_BIT:
						if (!isConstructed(v2) && getObjectType(v2)!=T_CLASS)
							return true;
						return false;
					default:
						return false;
				}
				break;
			}
			case ATOM_OBJECTPTR:
				if (isNumber(a))
					break;
				return false;
			default: // double
				break;
		}
		switch(v2.uintval & ATOMTYPE_TYPE_BITS)
		{
			case ATOM_NUMBERPTR:
			case ATOM_INTEGER:
			case ATOM_UINTEGER:
			case ATOM_U_INTEGERPTR:
				break;
			case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
			{
				switch (v2.uintval&ATOMTYPE_BIT_FLAGS)
				{
					case ATOMTYPE_NULL_BIT:
						if (!isConstructed(a) && getObjectType(a)!=T_CLASS)
							return true;
						return false;
					default:
						return false;
				}
				break;
			}
			case ATOM_OBJECTPTR:
				if (isNumber(v2))
					break;
				return false;
			default: // double
				break;
		}
	}
	return isEqual(a,wrk,v2);
}

FORCE_INLINE bool asAtomHandler::isConstructed(const asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
		case ATOM_UINTEGER:
		case ATOM_NUMBERPTR:
			return true;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
			return isValid(a);
		case ATOM_U_INTEGERPTR:
		case ATOM_STRINGPTR:
		case ATOM_OBJECTPTR:
			return isObject(a) && getObjectNoCheck(a)->isConstructed();
		default: // double
			return true;
	}
}

FORCE_INLINE bool asAtomHandler::isPrimitive(const asAtom& a)
{
	// ECMA 3, section 4.3.2, T_INTEGER and T_UINTEGER are added
	// because they are special cases of Number
	return isUndefined(a) || isNull(a) || isNumber(a) || isString(a) || isInteger(a)|| isUInteger(a) || isBool(a);
}
FORCE_INLINE bool asAtomHandler::checkArgumentConversion(const asAtom& a,const asAtom& obj)
{
	if ((a.uintval & ATOMTYPE_TYPE_BITS) == (obj.uintval & ATOMTYPE_TYPE_BITS))
	{
		if ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_OBJECTPTR)
			return getObjectNoCheck(a)->getObjectType() == getObjectNoCheck(obj)->getObjectType();
		return true;
	}
	if (isNumeric(a) && isNumeric(obj))
		return true;
	if (isString(a) && isString(obj))
		return true;
	return asAtomHandler::isInvalid(obj);
}
FORCE_INLINE bool asAtomHandler::checkArgumentConversionSubtype(uint32_t subtype,const asAtom& obj)
{
	if ((obj.uintval & ATOMTYPE_TYPE_BITS) == ATOM_OBJECTPTR)
		return getObjectNoCheck(obj)->getSubtype() == subtype;
	return asAtomHandler::isInvalid(obj);
}

FORCE_INLINE void asAtomHandler::setInt(asAtom& a, int64_t val)
{
	const int32_t val32 = val;
	a.uintval = (uint64_t)(((uint32_t)val32)|ATOM_INTEGER);
}

FORCE_INLINE void asAtomHandler::setUInt(asAtom& a, uint32_t val)
{
	a.uintval = ((uint64_t)val)|ATOM_UINTEGER;
}

FORCE_INLINE void asAtomHandler::setBool(asAtom& a,bool val)
{
	a.uintval = ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_BOOL_BIT | (val ? ATOMTYPE_BOOL_VALUE_BIT : 0);
}

FORCE_INLINE void asAtomHandler::setNull(asAtom& a)
{
	a.uintval = ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_NULL_BIT;
}
FORCE_INLINE void asAtomHandler::setUndefined(asAtom& a)
{
	a.uintval = ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID | ATOMTYPE_UNDEFINED_BIT;
}
FORCE_INLINE bool asAtomHandler::increment(asAtom& a, ASWorker* wrk, bool replace)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval&ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_NULL_BIT:
					setInt(a,1);
					break;
				case ATOMTYPE_UNDEFINED_BIT:
					setNumber(a,numeric_limits<double>::quiet_NaN());
					break;
				case ATOMTYPE_BOOL_BIT:
					setInt(a,(a.uintval & ATOMTYPE_BOOL_VALUE_BIT ? 1 : 0)+1);
					break;
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(wrk,a.uintval & ATOMTYPE_32BIT_BITS);
					number_t n = s->toNumber();
					setNumber(a,n+1);
					s->decRef();
					break;
				}
				default:
					return true;
			}
			break;
		}
		case ATOM_INTEGER:
			setInt(a,int32_t(a.uintval & ATOMTYPE_32BIT_BITS)+1);
			break;
		case ATOM_UINTEGER:
			setUInt(a,(a.uintval & ATOMTYPE_32BIT_BITS)+1);
			break;
		case ATOM_NUMBERPTR:
		{
			number_t n = getObjectNoCheck(a)->toNumber();
			if (USUALLY_FALSE(std::isnan(n) || std::isinf(n)))
				break;
			else if(trunc(n) == n && n >= INT32_MIN && n < UINT32_MAX)
			{
				if (replace)
					ASATOM_DECREF(a);
				if (n < INT32_MAX)
					asAtomHandler::setInt(a,n+1);
				else
					asAtomHandler::setUInt(a,n+1);
			}
			else
				setNumber(a,n+1);
			break;
		}
		default:
		{
			number_t n=toNumber(a);
			if (replace)
				ASATOM_DECREF(a);
			if (std::isnan(n) || std::isinf(n))
				setNumber(a,n);
			else if(trunc(n) == n && n >= INT32_MIN && n < UINT32_MAX)
			{
				if (n < INT32_MAX)
					asAtomHandler::setInt(a,n+1);
				else
					asAtomHandler::setUInt(a,n+1);
			}
			else
				setNumber(a,n+1);
			break;
		}
	}
	return true;
}

FORCE_INLINE bool asAtomHandler::decrement(asAtom& a, ASWorker* wrk, bool replace)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval&ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_NULL_BIT:
					setInt(a,-1);
					break;
				case ATOMTYPE_UNDEFINED_BIT:
					setNumber(a,numeric_limits<double>::quiet_NaN());
					break;
				case ATOMTYPE_BOOL_BIT:
					setInt(a,(a.uintval & ATOMTYPE_BOOL_VALUE_BIT ? 1 : 0)-1);
					break;
				case ATOMTYPE_STRINGID_BIT:
				{
					ASObject* s = abstract_s(wrk,a.uintval & ATOMTYPE_32BIT_BITS);
					number_t n = s->toNumber();
					setNumber(a,n-1);
					s->decRef();
					break;
				}
				default:
					return true;
			}
			break;
		}
		case ATOM_INTEGER:
			setInt(a,(a.uintval & ATOMTYPE_32BIT_BITS)-1);
			break;
		case ATOM_UINTEGER:
		{
			if ((a.uintval & ATOMTYPE_32BIT_BITS) > 0)
				setUInt(a,(a.uintval & ATOMTYPE_32BIT_BITS)-1);
			else
				setInt(a,-1);
			break;
		}
		case ATOM_NUMBERPTR:
		{
			number_t n = getObjectNoCheck(a)->toNumber();
			if (USUALLY_FALSE(std::isnan(n) || std::isinf(n)))
				break;
			else if(trunc(n) == n && n > INT32_MIN && n <= UINT32_MAX)
			{
				if (replace)
					ASATOM_DECREF(a);
				if (n <= INT32_MAX)
					asAtomHandler::setInt(a,n-1);
				else
					asAtomHandler::setUInt(a,n-1);
			}
			else
				setNumber(a,n-1);
			break;
		}
		default:
		{
			number_t n=toNumber(a);
			if (replace)
				ASATOM_DECREF(a);
			if (std::isnan(n) || std::isinf(n))
				setNumber(a,n);
			else if(trunc(n) == n && n > INT32_MIN && n <= UINT32_MAX)
			{
				if (n <= INT32_MAX)
					asAtomHandler::setInt(a,n-1);
				else
					asAtomHandler::setUInt(a,n-1);
			}
			else
				setNumber(a,n-1);
			break;
		}
	}
	return true;
}

FORCE_INLINE void asAtomHandler::increment_i(asAtom& a, int32_t amount)
{
	if ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER)
		setInt(a,int32_t(a.uintval & ATOMTYPE_32BIT_BITS)+amount);
	else
		setInt(a,toInt(a)+amount);
}
FORCE_INLINE void asAtomHandler::decrement_i(asAtom& a, int32_t amount)
{
	if ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER)
		setInt(a,int32_t(a.uintval & ATOMTYPE_32BIT_BITS)-amount);
	else
		setInt(a,toInt(a)-amount);
}

FORCE_INLINE void asAtomHandler::bit_xor(asAtom& a, asAtom &v1)
{
	int32_t i1=toInt(v1);
	int32_t i2=toInt(a);
	LOG_CALL("bitXor " << std::hex << i1 << '^' << i2 << std::dec);
	setInt(a,i1^i2);
}

FORCE_INLINE void asAtomHandler::bitnot(asAtom& a)
{
	int32_t i1=toInt(a);
	LOG_CALL("bitNot " << std::hex << i1 << std::dec);
	setInt(a,~i1);
}

FORCE_INLINE void asAtomHandler::subtract(asAtom& a, ASWorker *wrk, asAtom &v2, bool forceint)
{
	if( ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER) &&
		(isInteger(v2) || (v2.uintval & ATOMTYPE_TYPE_BITS) ==ATOM_UINTEGER))
	{
		int64_t num1=toInt64(a);
		int64_t num2=toInt64(v2);

		LOG_CALL("subtractI " << num1 << '-' << num2);
		int64_t res = num1-num2;
		if (forceint || (res > INT32_MIN && res < INT32_MAX))
			setInt(a,int32_t(res));
		else if (res >= 0 && res < UINT32_MAX)
			setUInt(a,res);
		else
			a = fromNumber(res);
	}
	else
	{
		number_t num2=getNumber(wrk,v2);
		number_t num1=getNumber(wrk,a);

		LOG_CALL("subtract " << num1 << '-' << num2);
		if (forceint)
			setInt(a,num1-num2);
		else
			a = fromNumber(num1-num2);
	}
}
FORCE_INLINE void asAtomHandler::subtractreplace(asAtom& ret, ASWorker* wrk, const asAtom &v1, const asAtom &v2, bool forceint)
{
	if( ((v1.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (v1.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER) &&
		(isInteger(v2) || (v2.uintval & ATOMTYPE_TYPE_BITS) ==ATOM_UINTEGER))
	{
		int64_t num1=toInt64(v1);
		int64_t num2=toInt64(v2);

		LOG_CALL("subtractreplaceI " << num1 << '-' << num2);
		ASATOM_DECREF(ret);
		int64_t res = num1-num2;
		if (forceint || (res > INT32_MIN && res < INT32_MAX))
			setInt(ret,int32_t(res));
		else if (res >= 0 && res < UINT32_MAX)
			setUInt(ret,res);
		else
			setNumber(ret,res);
	}
	else
	{
		number_t num2=getNumber(wrk,v2);
		number_t num1=getNumber(wrk,v1);

		ASObject* o = getObject(ret);
		LOG_CALL("subtractreplace "  << num1 << '-' << num2);
		if (forceint)
			setInt(ret,num1-num2);
		else
			setNumber(ret,num1-num2);
		if (o)
			o->decRef();
	}
}

FORCE_INLINE void asAtomHandler::multiply(asAtom& a, ASWorker* wrk, asAtom &v2, bool forceint)
{
	if( ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER) &&
		(isInteger(v2) || (v2.uintval & ATOMTYPE_TYPE_BITS) ==ATOM_UINTEGER))
	{
		int64_t num1=toInt64(a);
		int64_t num2=toInt64(v2);

		LOG_CALL("multiplyI " << num1 << '*' << num2);
		int64_t res = num1*num2;
		if (forceint || (res > INT32_MIN && res < INT32_MAX))
			setInt(a,int32_t(res));
		else if (res >= 0 && res < UINT32_MAX)
			setUInt(a,res);
		else
			a = fromNumber(res);
	}
	else
	{
		double num1=getNumber(wrk,v2);
		double num2=getNumber(wrk,a);
		LOG_CALL("multiply "  << num1 << '*' << num2);
		if (forceint)
			setInt(a,num1*num2);
		else
			a = fromNumber(num1*num2);
	}
}

FORCE_INLINE void asAtomHandler::multiplyreplace(asAtom& ret, ASWorker* wrk, const asAtom& v1, const asAtom &v2, bool forceint)
{
	if( ((v1.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (v1.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER) &&
		(isInteger(v2) || (v2.uintval & ATOMTYPE_TYPE_BITS) ==ATOM_UINTEGER))
	{
		int64_t num1=toInt64(v1);
		int64_t num2=toInt64(v2);

		LOG_CALL("multiplyreplaceI " << num1 << '*' << num2);
		ASObject* o = getObject(ret);
		int64_t res = num1*num2;

		if (forceint || (res > INT32_MIN && res < INT32_MAX))
			setInt(ret,int32_t(res));
		else if (res >= 0 && res < UINT32_MAX)
			setUInt(ret,res);
		else
			setNumber(ret,res);
		if (o)
			o->decRef();
	}
	else
	{
		double num1=getNumber(wrk,v2);
		double num2=getNumber(wrk,v1);
		ASObject* o = getObject(ret);
		LOG_CALL("multiplyreplace "  << num1 << '*' << num2);
		if (forceint)
			setInt(ret,num1*num2);
		else
			setNumber(ret,num1*num2);
		if (o)
			o->decRef();
		LOG_CALL("multiplyreplace done "  << num1*num2<<" "<<asAtomHandler::toDebugString(ret));
	}
}

FORCE_INLINE void asAtomHandler::divide(asAtom& a, ASWorker* wrk, asAtom &v2, bool forceint)
{
	double num1=getNumber(wrk,a);
	double num2=getNumber(wrk,v2);

	LOG_CALL("divide "  << num1 << '/' << num2);
	// handling of infinity according to ECMA-262, chapter 11.5.2
	if (std::isinf(num1))
	{
		if (std::isinf(num2) || std::isnan(num2))
			a = fromNumber(numeric_limits<double>::quiet_NaN());
		else
		{
			bool needssign = (std::signbit(num1) || std::signbit(num2)) && !(std::signbit(num1) && std::signbit(num2));
			a = fromNumber(needssign  ? -numeric_limits<double>::infinity() : numeric_limits<double>::infinity());
		}
	}
	else if (forceint)
		setInt(a,num1/num2);
	else
		a = fromNumber(num1/num2);
}
FORCE_INLINE void asAtomHandler::dividereplace(asAtom& ret, ASWorker* wrk, const asAtom& v1, const asAtom &v2, bool forceint)
{
	double num1=getNumber(wrk,v1);
	double num2=getNumber(wrk,v2);

	number_t res=0;
	LOG_CALL("divide "  << num1 << '/' << num2);
	// handling of infinity according to ECMA-262, chapter 11.5.2
	if (std::isinf(num1))
	{
		if (std::isinf(num2) || std::isnan(num2))
			res = numeric_limits<double>::quiet_NaN();
		else
		{
			bool needssign = (std::signbit(num1) || std::signbit(num2)) && !(std::signbit(num1) && std::signbit(num2));
			res = needssign  ? -numeric_limits<double>::infinity() : numeric_limits<double>::infinity();
		}
	}
	else
		res = num1/num2;

	ASObject* o = getObject(ret);
	LOG_CALL("dividereplace "  << num1 << '/' << num2);
	if (forceint)
		setInt(ret,res);
	else
		setNumber(ret,res);
	if (o)
		o->decRef();
}

FORCE_INLINE void asAtomHandler::modulo(asAtom& a, asAtom &v2, bool forceint)
{
	// if both values are Integers the result is also an int
	if( ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER) &&
		(isInteger(v2) || (v2.uintval & ATOMTYPE_TYPE_BITS) ==ATOM_UINTEGER))
	{
		int32_t num1=toInt(a);
		int32_t num2=toInt(v2);
		LOG_CALL("moduloI "  << num1 << '%' << num2);
		if (!forceint && num2 == 0)
			setNumber(a,numeric_limits<double>::quiet_NaN());
		else
			setInt(a,num1%num2);
	}
	else
	{
		number_t num1=toNumber(a);
		number_t num2=toNumber(v2);
		LOG_CALL("modulo "  << num1 << '%' << num2);
		/* fmod returns NaN if num2 == 0 as the spec mandates */
		if (forceint)
			setInt(a,::fmod(num1,num2));
		else
			a = fromNumber(::fmod(num1,num2));
	}
}
FORCE_INLINE void asAtomHandler::moduloreplace(asAtom& ret, ASWorker* wrk, const asAtom& v1, const asAtom &v2, bool forceint)
{
	// if both values are Integers the result is also an int
	if( ((v1.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || (v1.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER) &&
		(isInteger(v2) || (v2.uintval & ATOMTYPE_TYPE_BITS) ==ATOM_UINTEGER))
	{
		int32_t num1=toInt(v1);
		int32_t num2=toInt(v2);
		ASATOM_DECREF(ret);
		LOG_CALL("moduloreplaceI "  << num1 << '%' << num2);
		if (!forceint && num2 == 0)
			setNumber(ret,numeric_limits<double>::quiet_NaN());
		else
			setInt(ret,num2 == 0 ? 0 :num1%num2);
	}
	else
	{
		number_t num1=getNumber(wrk,v1);
		number_t num2=getNumber(wrk,v2);
		LOG_CALL("moduloreplace "  << num1 << '%' << num2);
		/* fmod returns NaN if num2 == 0 as the spec mandates */
		ASObject* o = getObject(ret);
		if (forceint)
			setInt(ret,::fmod(num1,num2));
		else
			setNumber(ret,::fmod(num1,num2));
		if (o)
			o->decRef();
	}
}

FORCE_INLINE void asAtomHandler::lshift(asAtom& a, ASWorker* wrk, asAtom &v1)
{
	int32_t i2=toInt(a);
	uint32_t i1=getUInt(wrk,v1)&0x1f;
	LOG_CALL("lShift "<<std::hex<<i2<<"<<"<<i1<<std::dec);
	//Left shift are supposed to always work in 32bit
	setInt(a,i2<<i1);
}

FORCE_INLINE void asAtomHandler::rshift(asAtom& a, ASWorker* wrk, asAtom &v1)
{
	int32_t i2=toInt(a);
	uint32_t i1=getUInt(wrk,v1)&0x1f;
	LOG_CALL("rShift "<<std::hex<<i2<<">>"<<i1<<std::dec);
	setInt(a,i2>>i1);
}

FORCE_INLINE void asAtomHandler::urshift(asAtom& a, ASWorker* wrk, asAtom &v1)
{
	uint32_t i2=getUInt(wrk,a);
	uint32_t i1=getUInt(wrk,v1)&0x1f;
	LOG_CALL("urShift "<<std::hex<<i2<<">>"<<i1<<std::dec);
	setUInt(a,i2>>i1);
}
FORCE_INLINE void asAtomHandler::bit_and(asAtom& a, asAtom &v1)
{
	int32_t i1=toInt(v1);
	int32_t i2=toInt(a);
	LOG_CALL("bitAnd_oo " << std::hex << i1 << '&' << i2 << std::dec);
	setInt(a,i1&i2);
}
FORCE_INLINE void asAtomHandler::bit_or(asAtom& a, asAtom &v1)
{
	int32_t i1=toInt(v1);
	int32_t i2=toInt(a);
	LOG_CALL("bitOr " << std::hex << i1 << '|' << i2 << std::dec);
	setInt(a,i1|i2);
}
FORCE_INLINE void asAtomHandler::_not(asAtom& a)
{
	LOG_CALL("not:" <<toDebugString(a)<<" "<<!Boolean_concrete(a));

	bool ret=!Boolean_concrete(a);
	ASATOM_DECREF(a);
	setBool(a,ret);
}

FORCE_INLINE void asAtomHandler::negate_i(asAtom& a)
{
	LOG_CALL("negate_i");
	int n=toInt(a);
	setInt(a,-n);
}

FORCE_INLINE void asAtomHandler::add_i(asAtom& a, asAtom &v2)
{
	int64_t num2=toInt(v2);
	int64_t num1=toInt(a);

	int64_t res = num1+num2;
	LOG_CALL("add_i " << num1 << '+' << num2 <<'='<<(int32_t)res);
	setInt(a,res);
}

FORCE_INLINE void asAtomHandler::subtract_i(asAtom& a, asAtom &v2)
{
	int num2=toInt(v2);
	int num1=toInt(a);

	LOG_CALL("subtract_i " << num1 << '-' << num2);
	setInt(a,num1-num2);
}

FORCE_INLINE void asAtomHandler::multiply_i(asAtom& a, asAtom &v2)
{
	int num1=toInt(a);
	int num2=toInt(v2);
	LOG_CALL("multiply_i "  << num1 << '*' << num2);
	int64_t res = num1*num2;
	setInt(a,res);
}

FORCE_INLINE bool asAtomHandler::isNumeric(const asAtom& a)
{
	return (isInteger(a) || isUInteger(a) || isNumber(a));
}
FORCE_INLINE bool asAtomHandler::isNumberPtr(const asAtom& a)
{
	return (a.uintval & ATOMTYPE_TYPE_BITS)==ATOM_NUMBERPTR;
}
FORCE_INLINE bool asAtomHandler::isNumber(const asAtom& a)
{
	return (a.uintval & 0xfff8000000000000) != 0xfff8000000000000
		|| a.uintval == 0xfff8000000000000 // negative infinity
		|| ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_NUMBERPTR && isObject(a) && getObjectNoCheck(a)->getObjectType() == T_NUMBER);
}
FORCE_INLINE bool asAtomHandler::isInteger(const asAtom& a)
{
	return (a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_INTEGER || ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_U_INTEGERPTR && isObject(a) && getObjectNoCheck(a)->getObjectType() == T_INTEGER);
}
FORCE_INLINE bool asAtomHandler::isUInteger(const asAtom& a)
{
	return (a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_UINTEGER || ((a.uintval & ATOMTYPE_TYPE_BITS) == ATOM_U_INTEGERPTR && isObject(a) && getObjectNoCheck(a)->getObjectType() == T_UINTEGER);
}
FORCE_INLINE asAtom asAtomHandler::fromObjectNoPrimitive(ASObject* obj)
{
	assert(!obj->isPrimitive());
	asAtom a;
	a.uintval = ATOM_OBJECTPTR | ((LIGHTSPARK_ATOM_VALTYPE)obj);
	return a;
}

FORCE_INLINE SWFOBJECT_TYPE asAtomHandler::getObjectType(const asAtom& a)
{
	switch (a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INTEGER:
			return T_INTEGER;
		case ATOM_UINTEGER:
			return T_UINTEGER;
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
			switch (a.uintval&ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_NULL_BIT:
					return T_NULL;
				case ATOMTYPE_UNDEFINED_BIT:
					return T_UNDEFINED;
				case ATOMTYPE_BOOL_BIT:
					return T_BOOLEAN;
				case ATOMTYPE_STRINGID_BIT:
					return T_STRING;
				default:
					return T_INVALID;
			}
		case ATOM_NUMBERPTR:
			return T_NUMBER;
		case ATOM_STRINGPTR:
			return T_STRING;
		case ATOM_U_INTEGERPTR:
		case ATOM_OBJECTPTR:
			return isObject(a) ? getObjectNoCheck(a)->getObjectType() : T_INVALID;
		default:
			return T_NUMBER;
	}
}
FORCE_INLINE asAtom asAtomHandler::typeOf(asAtom& a)
{
	BUILTIN_STRINGS ret=BUILTIN_STRINGS::STRING_OBJECT;
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval&ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_NULL_BIT:
					ret= BUILTIN_STRINGS::STRING_OBJECT;
					break;
				case ATOMTYPE_UNDEFINED_BIT:
					ret=BUILTIN_STRINGS::STRING_UNDEFINED;
					break;
				case ATOMTYPE_BOOL_BIT:
					ret=BUILTIN_STRINGS::STRING_BOOLEAN;
					break;
				case ATOMTYPE_STRINGID_BIT:
					ret = BUILTIN_STRINGS::STRING_STRING;
					break;
				default:
					break;
			}
			break;
		}
		case ATOM_OBJECTPTR:
			if(getObjectNoCheck(a)->is<XML>() || getObjectNoCheck(a)->is<XMLList>())
				ret = BUILTIN_STRINGS::STRING_XML;
			if(getObjectNoCheck(a)->is<Number>() || getObjectNoCheck(a)->is<Integer>() || getObjectNoCheck(a)->is<UInteger>())
				ret = BUILTIN_STRINGS::STRING_NUMBER;
			if(getObjectNoCheck(a)->is<ASString>())
				ret = BUILTIN_STRINGS::STRING_STRING;
			if(getObjectNoCheck(a)->is<IFunction>())
				ret = BUILTIN_STRINGS::STRING_FUNCTION_LOWERCASE;
			if(getObjectNoCheck(a)->is<Undefined>())
				ret = BUILTIN_STRINGS::STRING_UNDEFINED;
			if(getObjectNoCheck(a)->is<Boolean>())
				ret = BUILTIN_STRINGS::STRING_BOOLEAN;
			break;
		case ATOM_NUMBERPTR:
		case ATOM_INTEGER:
		case ATOM_UINTEGER:
		case ATOM_U_INTEGERPTR:
			ret=BUILTIN_STRINGS::STRING_NUMBER;
			break;
		case ATOM_STRINGPTR:
			ret = BUILTIN_STRINGS::STRING_STRING;
			break;
		default:
			ret=BUILTIN_STRINGS::STRING_NUMBER;
			break;
	}
	return asAtomHandler::fromStringID(ret);
}
bool asAtomHandler::isEqual(asAtom& a, ASWorker* wrk, asAtom &v2)
{
	if ((((a.uintval ^ ATOM_INTEGER) | (v2.uintval ^ ATOM_INTEGER)) & ATOMTYPE_TYPE_BITS) == 0)
		return (a.uintval == v2.uintval);
	if (a.uintval == v2.uintval &&
			!isNumber(a)) // number needs special handling for NaN
		return true;
	return isEqualIntern(a,wrk,v2);
}
TRISTATE asAtomHandler::isLess(asAtom& a, ASWorker* wrk, asAtom &v2)
{
	if ((((a.uintval ^ ATOM_INTEGER) | (v2.uintval ^ ATOM_INTEGER)) & ATOMTYPE_TYPE_BITS) == 0)
		return (getInt(a) < getInt(v2))?TTRUE:TFALSE;
	if (a.uintval == v2.uintval &&
			!isNumber(a)) // number needs special handling for NaN
	{
		return a.uintval == (ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID|ATOMTYPE_UNDEFINED_BIT) ? TUNDEFINED : TFALSE;
	}
	return isLessIntern(a,wrk,v2);
}
/* implements ecma3's ToBoolean() operation, see section 9.2, but returns the value instead of an Boolean object */
FORCE_INLINE bool asAtomHandler::Boolean_concrete(asAtom& a)
{
	switch(a.uintval & ATOMTYPE_TYPE_BITS)
	{
		case ATOM_INVALID_UNDEFINED_NULL_BOOL_STRINGID:
		{
			switch (a.uintval&ATOMTYPE_BIT_FLAGS)
			{
				case ATOMTYPE_NULL_BIT:
				case ATOMTYPE_UNDEFINED_BIT:
					return false;
				case ATOMTYPE_BOOL_BIT:
					return (a.uintval&ATOMTYPE_BOOL_VALUE_BIT) ? 1 : 0;
				case ATOMTYPE_STRINGID_BIT:
					return (a.uintval & ATOMTYPE_32BIT_BITS) != BUILTIN_STRINGS::EMPTY;
				default:
					return false;
			}
			break;
		}
		case ATOM_NUMBERPTR:
			return toNumber(a) != 0.0 && !std::isnan(toNumber(a));
		case ATOM_INTEGER:
			return (a.uintval & ATOMTYPE_32BIT_BITS) != 0;
		case ATOM_UINTEGER:
			return (a.uintval & ATOMTYPE_32BIT_BITS) != 0;
		case ATOM_STRINGPTR:
		case ATOM_OBJECTPTR:
			return Boolean_concrete_object(a);
		default:
			return a.dval != 0.0 && !std::isnan(a.dval);
	}
}

FORCE_INLINE bool asAtomHandler::isFunction(const asAtom& a) { return isObject(a) && getObjectNoCheck(a)->is<IFunction>(); }
FORCE_INLINE bool asAtomHandler::isString(const asAtom& a) { return isStringID(a) || (isObject(a) && getObjectNoCheck(a)->is<ASString>()); }
FORCE_INLINE bool asAtomHandler::isQName(const asAtom& a) { return getObject(a) && getObjectNoCheck(a)->is<ASQName>(); }
FORCE_INLINE bool asAtomHandler::isNamespace(const asAtom& a) { return isObject(a) && getObjectNoCheck(a)->is<Namespace>(); }
FORCE_INLINE bool asAtomHandler::isArray(const asAtom& a) { return isObject(a) && getObjectNoCheck(a)->is<Array>(); }
FORCE_INLINE bool asAtomHandler::isClass(const asAtom& a) { return isObject(a) && getObjectNoCheck(a)->is<Class_base>(); }
FORCE_INLINE bool asAtomHandler::isTemplate(const asAtom& a) { return isObject(a) && getObjectNoCheck(a)->getObjectType() == T_TEMPLATE; }
FORCE_INLINE bool asAtomHandler::isAccessible(const asAtom& a)
{
	return ((a.uintval & ATOMTYPE_OBJECT_BITS)!=ATOMTYPE_OBJECT_BITS)
		   || !((ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS))->getCached()
		   || ((ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS))->getInDestruction();
}
FORCE_INLINE bool asAtomHandler::isAccessibleObject(const asAtom& a)
{
	return ((a.uintval & ATOMTYPE_OBJECT_BITS) == ATOMTYPE_OBJECT_BITS)
		   && !((ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS))->getCached()
		   && !((ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS))->getInDestruction();
}

FORCE_INLINE ASObject* asAtomHandler::getObject(const asAtom& a)
{
	assert(isAccessible(a));
	return (a.uintval & ATOMTYPE_OBJECT_BITS) == ATOMTYPE_OBJECT_BITS
			   ? (ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS) : nullptr;
}
FORCE_INLINE ASObject* asAtomHandler::getObjectNoCheck(const asAtom& a)
{
	assert(((a.uintval & ATOMTYPE_OBJECT_BITS) == ATOMTYPE_OBJECT_BITS)
		   || !((ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS))->getCached()
		   || ((ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS))->getInDestruction());
	return (ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS);
}
FORCE_INLINE void asAtomHandler::resetCached(const asAtom& a)
{
	ASObject* o = (a.uintval & ATOMTYPE_OBJECT_BITS) == ATOMTYPE_OBJECT_BITS
					  ? (ASObject*)((a.uintval& ~((LIGHTSPARK_ATOM_VALTYPE)ATOMTYPE_TYPE_BITS)) & ATOMTYPE_POINTER_BITS) : nullptr;
	if (o)
		o->resetCached();
}

inline ASObject* asfreelist::getObjectFromFreeList()
{
	assert(freelistsize>=0);
	ASObject* o = freelistsize ? freelist[--freelistsize] :nullptr;
	LOG_CALL("getfromfreelist:"<<freelistsize<<" "<<o<<" "<<this);
	return o;
}
inline bool asfreelist::pushObjectToFreeList(ASObject *obj)
{
	if (freelistsize < FREELIST_SIZE)
	{
		assert(freelistsize>=0);
		LOG_CALL("pushtofreelist:"<<freelistsize<<" "<<obj<<" "<<this);
		obj->setCached();
		obj->resetRefCount();
		freelist[freelistsize++]=obj;
		return true;
	}
	return false;
}

struct abc_limits {
	/* maxmium number of recursion allowed. See ScriptLimitsTag */
	uint32_t max_recursion;
	/* maxmium number of seconds for script execution. See ScriptLimitsTag */
	uint32_t script_timeout;
};

struct stacktrace_entry
{
	asAtom object;
	SyntheticFunction* function;
	void set(asAtom o, SyntheticFunction*f) { object=o; function=f; }
};

struct stacktrace_string_entry
{
	uint32_t clsname;
	uint32_t init;
	uint32_t function;
	uint32_t ns;
	uint32_t methodnumber;
	bool isGetter:1;
	bool isSetter:1;
};
typedef std::vector<stacktrace_string_entry> StackTraceList;
}
#endif /* ASOBJECT_H */
