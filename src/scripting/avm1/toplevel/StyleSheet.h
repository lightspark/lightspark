/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#ifndef SCRIPTING_AVM1_TOPLEVEL_STYLESHEET_H
#define SCRIPTING_AVM1_TOPLEVEL_STYLESHEET_H 1

#include "backends/html/style_sheet.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/object.h"

// Based on Ruffle's `avm1::globals::style_sheet` crate.

namespace lightspark
{

class AVM1Activation;
class AVM1Context;
class AVM1DeclContext;
class AVM1SystemClass;
class AVM1Value;
class GcContext;

class AVM1StyleSheet : public AVM1Object, public StyleSheet
{
public:
	AVM1StyleSheet(AVM1Activation& act);
	static GcPtr<AVM1SystemClass> createClass
	(
		AVM1DeclContext& ctx,
		const GcPtr<AVM1Object>& superProto
	);

	AVM1_FUNCTION_DECL(ctor);

	AVM1_FUNCTION_TYPE_DECL(AVM1StyleSheet, getStyle);
	AVM1_FUNCTION_TYPE_DECL(AVM1StyleSheet, setStyle);
	AVM1_FUNCTION_TYPE_DECL(AVM1StyleSheet, clear);
	AVM1_FUNCTION_TYPE_DECL(AVM1StyleSheet, getStyleNames);
	AVM1_FUNCTION_TYPE_DECL(AVM1StyleSheet, transform);
	AVM1_FUNCTION_TYPE_DECL(AVM1StyleSheet, parseCSS);
};

}
#endif /* SCRIPTING_AVM1_TOPLEVEL_STYLESHEET_H */
