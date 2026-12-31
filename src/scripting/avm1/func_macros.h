/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2025-2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#ifndef SCRIPTING_AVM1_FUNC_MACROS_H
#define SCRIPTING_AVM1_FUNC_MACROS_H 1

#include "utils/constexpr_lambda.h"

#define AVM1_GETTER_T_ARGS(type) \
	AVM1Activation& act, \
	type _this
#define AVM1_GETTER_T_DECL(type, name) \
	static AVM1Value get##name(AVM1_GETTER_T_ARGS(type))
#define AVM1_GETTER_T_BODY(type, class, name) \
	AVM1Value class::get##name(AVM1_GETTER_T_ARGS(type))

#define AVM1_SETTER_T_ARGS(type) \
	AVM1Activation& act, \
	type _this, \
	const AVM1Value& value
#define AVM1_SETTER_T_DECL(type, name) \
	static void set##name(AVM1_SETTER_T_ARGS(type))

#define AVM1_SETTER_T_BODY(type, class, name) \
	void class::set##name(AVM1_SETTER_T_ARGS(type))

#define AVM1_PROPERTY_T_DECL(type, name) \
	AVM1_GETTER_T_DECL(type, name); \
	AVM1_SETTER_T_DECL(type, name)

#define AVM1_FUNCTION_T_ARGS(type) \
	AVM1Activation& act, \
	type _this, \
	const std::vector<AVM1Value>& args
#define AVM1_FUNCTION_T_DECL(type, name, ...) \
	static AVM1Value name(AVM1_FUNCTION_T_ARGS(type), ##__VA_ARGS__)

#define AVM1_FUNCTION_T_BODY(type, class, name, ...) \
	AVM1Value class::name(AVM1_FUNCTION_T_ARGS(type), ##__VA_ARGS__)

#define AVM1_GETTER_REF_TYPE_ARGS(type) \
	AVM1_GETTER_T_ARGS(type&)
#define AVM1_GETTER_REF_TYPE_DECL(type, name) \
	AVM1_GETTER_T_DECL(type&, name)
#define AVM1_GETTER_REF_TYPE_BODY(type, class, name) \
	AVM1_GETTER_T_BODY(type&, class, name)

#define AVM1_SETTER_REF_TYPE_ARGS(type) \
	AVM1_SETTER_T_ARGS(type&)
#define AVM1_SETTER_REF_TYPE_DECL(type, name) \
	AVM1_SETTER_T_DECL(type&, name)
#define AVM1_SETTER_REF_TYPE_BODY(type, class, name) \
	AVM1_SETTER_T_BODY(type&, class, name)

#define AVM1_PROPERTY_REF_TYPE_DECL(type, name) \
	AVM1_PROPERTY_T_DECL(type&, name)

#define AVM1_FUNCTION_REF_TYPE_ARGS(type) \
	AVM1_FUNCTION_T_ARGS(type&)
#define AVM1_FUNCTION_REF_TYPE_DECL(type, name, ...) \
	AVM1_FUNCTION_T_DECL(type&, name, ##__VA_ARGS__)
#define AVM1_FUNCTION_REF_TYPE_BODY(type, class, name, ...) \
	AVM1_FUNCTION_T_BODY(type&, class, name, ##__VA_ARGS__)

#define AVM1_GETTER_TYPE_ARGS(type) \
	AVM1_GETTER_T_ARGS(const _GC<type>&)
#define AVM1_GETTER_TYPE_DECL(type, name) \
	AVM1_GETTER_T_DECL(const _GC<type>&, name)
#define AVM1_GETTER_TYPE_BODY(type, class, name) \
	AVM1_GETTER_T_BODY(const _GC<type>&, class, name)

#define AVM1_SETTER_TYPE_ARGS(type) \
	AVM1_SETTER_T_ARGS(const _GC<type>&)
#define AVM1_SETTER_TYPE_DECL(type, name) \
	AVM1_SETTER_T_DECL(const _GC<type>&, name)
#define AVM1_SETTER_TYPE_BODY(type, class, name) \
	AVM1_SETTER_T_BODY(const _GC<type>&, class, name)

#define AVM1_PROPERTY_TYPE_DECL(type, name) \
	AVM1_PROPERTY_T_DECL(const _GC<type>&, name)

#define AVM1_FUNCTION_TYPE_ARGS(type) \
	AVM1_FUNCTION_T_ARGS(const _GC<type>&)
#define AVM1_FUNCTION_TYPE_DECL(type, name, ...) \
	AVM1_FUNCTION_T_DECL(const _GC<type>&, name, ##__VA_ARGS__)
#define AVM1_FUNCTION_TYPE_BODY(type, class, name, ...) \
	AVM1_FUNCTION_T_BODY(const _GC<type>&, class, name, ##__VA_ARGS__)

#define AVM1_GETTER_ARGS AVM1_GETTER_TYPE_ARGS(AVM1Object)
#define AVM1_GETTER_DECL(name) AVM1_GETTER_TYPE_DECL(AVM1Object, name)
#define AVM1_GETTER_BODY(class, name) \
	AVM1_GETTER_TYPE_BODY(AVM1Object, class, name)

#define AVM1_SETTER_ARGS AVM1_SETTER_TYPE_ARGS(AVM1Object)
#define AVM1_SETTER_DECL(name) AVM1_SETTER_TYPE_DECL(AVM1Object, name)
#define AVM1_SETTER_BODY(class, name) \
	AVM1_SETTER_TYPE_BODY(AVM1Object, class, name)

#define AVM1_PROPERTY_DECL(name) \
	AVM1_PROPERTY_TYPE_DECL(AVM1Object, name)

#define AVM1_FUNCTION_ARGS AVM1_FUNCTION_TYPE_ARGS(AVM1Object)
#define AVM1_FUNCTION_DECL(name, ...) \
	AVM1_FUNCTION_TYPE_DECL(AVM1Object, name, ##__VA_ARGS__)
#define AVM1_FUNCTION_BODY(class, name, ...) \
	AVM1_FUNCTION_TYPE_BODY(AVM1Object, class, name, ##__VA_ARGS__)

#define AVM1_T_GETTER(type, func, op) CONSTEXPR_LAMBDA((AVM1_FUNCTION_ARGS) \
{ \
	if (!_this->is<type>()) \
		return AVM1Value::undefinedVal; \
	return o(get##func)(act, op(_this->as<type>())); \
})

#define AVM1_T_SETTER(type, func, op) CONSTEXPR_LAMBDA((AVM1_FUNCTION_ARGS) \
{ \
	if (!_this->is<type>()) \
		return AVM1Value::undefinedVal; \
	auto value = !args.empty() ? args[0] : AVM1Value::undefinedVal; \
	o(set##func)(act, op(_this->as<type>()), value); \
	return AVM1Value::undefinedVal; \
})

#define AVM1_T_FUNC(type, func, op) CONSTEXPR_LAMBDA((AVM1_FUNCTION_ARGS) \
{ \
	if (!_this->is<type>()) \
		return AVM1Value::undefinedVal; \
	return o(func)(act, op(_this->as<type>()), args); \
})

#define AVM1_REF_TYPE_GETTER(type, func) AVM1_T_GETTER(type, func, *)
#define AVM1_REF_TYPE_SETTER(type, func) AVM1_T_SETTER(type, func, *)
#define AVM1_REF_TYPE_FUNC(type, func) AVM1_T_FUNC(type, func, *)

#define AVM1_TYPE_GETTER(type, func) AVM1_T_GETTER(type, func, _MGC)
#define AVM1_TYPE_SETTER(type, func) AVM1_T_SETTER(type, func, _MGC)
#define AVM1_TYPE_FUNC(type, func) AVM1_T_FUNC(type, func, _MGC)

#define AVM1_GETTER(func) CONSTEXPR_LAMBDA((AVM1_FUNCTION_ARGS) \
{ \
	return o(get##func)(act, _this); \
})

#define AVM1_SETTER(func) CONSTEXPR_LAMBDA((AVM1_FUNCTION_ARGS) \
{ \
	auto value = !args.empty() ? args[0] : AVM1Value::undefinedVal; \
	o(set##func)(act, _this, value); \
	return AVM1Value::undefinedVal; \
})

#define AVM1_FUNCTION_T_PROTO(type, name, op, ...) \
	AVM1Decl(#name, AVM1_T_FUNC(type, name, op), ##__VA_ARGS__)

#define AVM1_GETTER_T_PROTO(type, name, funcName, op, ...) AVM1Decl \
( \
	#name, \
	AVM1_T_GETTER(type, funcName, op), \
	nullptr, \
	##__VA_ARGS__ \
)

#define AVM1_PROPERTY_T_PROTO(type, name, funcName, op, ...) AVM1Decl \
( \
	#name, \
	AVM1_T_GETTER(type, funcName, op), \
	AVM1_T_SETTER(type, funcName, op), \
	##__VA_ARGS__ \
)

#define AVM1_FUNCTION_REF_TYPE_PROTO(type, name, ...) \
	AVM1_FUNCTION_T_PROTO(type, name, *, ##__VA_ARGS__)
#define AVM1_GETTER_REF_TYPE_PROTO(type, name, funcName, ...) \
	AVM1_GETTER_T_PROTO(type, name, funcName, *, ##__VA_ARGS__)
#define AVM1_PROPERTY_REF_TYPE_PROTO(type, name, funcName, ...) \
	AVM1_PROPERTY_T_PROTO(type, name, funcName, *, ##__VA_ARGS__)

#define AVM1_FUNCTION_TYPE_PROTO(type, name, ...) \
	AVM1_FUNCTION_T_PROTO(type, name, _MGC, ##__VA_ARGS__)
#define AVM1_GETTER_TYPE_PROTO(type, name, funcName, ...) \
	AVM1_GETTER_T_PROTO(type, name, funcName, _MGC, ##__VA_ARGS__)
#define AVM1_PROPERTY_TYPE_PROTO(type, name, funcName, ...) \
	AVM1_PROPERTY_T_PROTO(type, name, funcName, _MGC, ##__VA_ARGS__)

#define AVM1_FUNCTION_PROTO(name, ...) \
	AVM1Decl(#name, o(name), ##__VA_ARGS__)

#define AVM1_GETTER_PROTO(name, funcName, ...) AVM1Decl \
( \
	#name, \
	AVM1_GETTER(funcName), \
	nullptr, \
	##__VA_ARGS__ \
)

#define AVM1_PROPERTY_PROTO(name, funcName, ...) AVM1Decl \
( \
	#name, \
	AVM1_GETTER(funcName), \
	AVM1_SETTER(funcName), \
	##__VA_ARGS__ \
)

#endif /* SCRIPTING_AVM1_FUNC_MACROS_H */
