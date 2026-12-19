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

#ifndef SCRIPTING_AVM1_TOPLEVEL_NETSTREAM_H
#define SCRIPTING_AVM1_TOPLEVEL_NETSTREAM_H 1

#include <utility>

#include "backends/net_stream.h"
#include "gc/ptr.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/object.h"
#include "tiny_string.h"
#include "utils/optional.h"
#include "utils/span.h"

// Based on Ruffle's `avm1::globals::netstream` crate.

namespace lightspark
{

class AMFValue;
class AVM1Activation;
class AVM1Array;
class AVM1DeclContext;
class NetStream;
class SystemState;

class AVM1NetStream : public AVM1Object, public NetStream
{
public:
	using NetStream::play;
	using NetStream::resume;
	using NetStream::pause;
	using NetStream::togglePause;
	using NetStream::close;
	using NetStream::seek;
	using NetStream::getBytesLoaded;
	using NetStream::getBytesTotal;
	using NetStream::getTime;
	using NetStream::getBufferLength;
	using NetStream::getBufferTime;
	using NetStream::setBufferTime;

	AVM1NetStream(AVM1Activation& act) :
	AVM1Object(act),
	NetStream(_MGC(this)) {}

	static GcPtr<AVM1SystemClass> createClass
	(
		AVM1DeclContext& ctx,
		const GcPtr<AVM1Object>& superProto
	);

	AVM1_FUNCTION_DECL(ctor);
	AVM1_GETTER_TYPE_DECL(AVM1NetStream, BufferLength);
	AVM1_PROPERTY_TYPE_DECL(AVM1NetStream, BufferTime);
	AVM1_GETTER_TYPE_DECL(AVM1NetStream, BytesLoaded);
	AVM1_GETTER_TYPE_DECL(AVM1NetStream, BytesTotal);
	AVM1_GETTER_TYPE_DECL(AVM1NetStream, Time);
	AVM1_FUNCTION_TYPE_DECL(AVM1NetStream, play);
	AVM1_FUNCTION_TYPE_DECL(AVM1NetStream, pause);
	AVM1_FUNCTION_TYPE_DECL(AVM1NetStream, seek);
};

}
#endif /* SCRIPTING_AVM1_TOPLEVEL_NETSTREAM_H */
