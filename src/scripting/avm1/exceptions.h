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

#ifndef SCRIPTING_AVM1_EXCEPTIONS_H
#define SCRIPTING_AVM1_EXCEPTIONS_H 1

#include "exceptions.h"

namespace lightspark
{

class AVM1Activation;
class tiny_string;

class AVM1Exception : public LightsparkException
{
public:
	enum class Type
	{
		MaxFunctionRecursion,
		MaxPrototypeRecursion,
		ScriptTimeout,
		MaxSpecialRecursion,
	};
private:
	Type type;
public:
	AVM1Exception(const Type& _type) : AVM1Exception("", _type) {}
	AVM1Exception
	(
		const std::string& str,
		const Type& _type
	) : LightsparkException(str), type(_type) {}

	const char* what() const throw()
	{
		return
		(
			!cause.empty() ?
			cause.c_str() :
			"AVM1 exception"
		);
	}

	tiny_string getErrorMsg(AVM1Activation& act) const;
	const Type& getType() const { return type; }
};

}
#endif /* SCRIPTING_AVM1_EXCEPTIONS_H */
