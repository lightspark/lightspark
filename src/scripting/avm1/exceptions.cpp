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

#include <sstream>

#include "scripting/avm1/activation.h"
#include "scripting/avm1/exceptions.h"
#include "scripting/flash/system/ASWorker.h"
#include "swf.h"
#include "tiny_string.h"

using namespace lightspark;

tiny_string AVM1Exception::getErrorMsg(AVM1Activation& act) const
{
	auto sys = act.getSys();
	switch (getType())
	{
		case Type::MaxFunctionRecursion:
		{
			std::stringstream s;
			auto maxDepth = sys->getMaxRecursion();
			s << "Reached maximum function recursion limit of " <<
			maxDepth;
			return s.str();
		}
		case Type::MaxPrototypeRecursion:
			return "Reached maximum prototype recursion limit";
		case Type::ScriptTimeout:
		{
			std::stringstream s;
			auto timeout = sys->getScriptTimeout();
			s << "Reached maximum script execution time of " <<
			timeout << " seconds";
			return s.str();
		}
		case Type::MaxSpecialRecursion:
			return "Reached maximum special function recursion limit of 66";
		default: return "";
	}
}
