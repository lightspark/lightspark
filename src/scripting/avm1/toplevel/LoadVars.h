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

#ifndef SCRIPTING_AVM1_TOPLEVEL_LOADVARS_H
#define SCRIPTING_AVM1_TOPLEVEL_LOADVARS_H 1

#include <utility>

#include "gc/ptr.h"
#include "scripting/avm1/function.h"
#include "utils/optional.h"

// Based on Ruffle's `avm1::globals::load_vars` crate.

namespace lightspark
{

class AVM1Activation;
class AVM1DeclContext;
class AVM1Object;
enum class RequestMethod;

class AVM1LoadVars
{
public:
	static GcPtr<AVM1SystemClass> createClass
	(
		AVM1DeclContext& ctx,
		const GcPtr<AVM1Object>& superProto
	);

	AVM1_FUNCTION_DECL(load);
	AVM1_FUNCTION_DECL(send);
	AVM1_FUNCTION_DECL(sendAndLoad);
	AVM1_FUNCTION_DECL(decode);
	AVM1_FUNCTION_DECL(getBytesLoaded);
	AVM1_FUNCTION_DECL(getBytesTotal);
	AVM1_FUNCTION_DECL(toString);
	AVM1_FUNCTION_DECL(onLoad);
	AVM1_FUNCTION_DECL(onData);
	AVM1_FUNCTION_DECL(addRequestHeader);

	static void loadImpl
	(
		AVM1Activation& act,
		const _GC<AVM1Object>& loaderObj,
		const tiny_string& url,
		const _NGC<AVM1Object>& sendObj = NullGc,
		const Optional<RequestMethod>& method = {}
	);
};

}
#endif /* SCRIPTING_AVM1_TOPLEVEL_LOADVARS_H */
