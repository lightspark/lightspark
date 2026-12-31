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

#include <initializer_list>

#include "backends/net_stream.h"
#include "gc/context.h"
#include "parsing/amf0_generator.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/prop.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/toplevel/NetStream.h"
#include "swf.h"
#include "tiny_string.h"
#include "utils/span.h"
#include "utils/timespec.h"

using namespace lightspark;

// Based on Ruffle's `avm1::globals::netstream` crate.

constexpr auto protoFlags =
(
	AVM1PropFlags::DontEnum |
	AVM1PropFlags::DontDelete
);

#define o(func) AVM1NetStream::func

static constexpr auto protoDecls =
{
	AVM1_GETTER_TYPE_PROTO(AVM1NetStream, bufferLength, BufferLength),
	AVM1_GETTER_TYPE_PROTO(AVM1NetStream, bufferTime, BufferTime),
	AVM1_GETTER_TYPE_PROTO(AVM1NetStream, bytesLoaded, BytesLoaded),
	AVM1_GETTER_TYPE_PROTO(AVM1NetStream, bytesTotal, BytesTotal),
	AVM1_GETTER_TYPE_PROTO(AVM1NetStream, time, Time),
	AVM1_FUNCTION_TYPE_PROTO(AVM1NetStream, play, protoFlags),
	AVM1_FUNCTION_TYPE_PROTO(AVM1NetStream, pause, protoFlags),
	AVM1_FUNCTION_TYPE_PROTO(AVM1NetStream, seek, protoFlags),
	AVM1_SETTER_FUNC_TYPE_PROTO(AVM1NetStream, BufferTime, protoFlags)
};

#undef o

GcPtr<AVM1SystemClass> AVM1NetStream::createClass
(
	AVM1DeclContext& ctx,
	const GcPtr<AVM1Object>& superProto
)
{
	auto _class = ctx.makeClass(ctor, superProto);

	ctx.definePropsOn(_class->proto, protoDecls);
	return _class;
}

AVM1_FUNCTION_BODY(AVM1NetStream, ctor)
{
	_this.constCast() = NEW_GC_PTR
	(
		act.getGcCtx(),
		AVM1NetStream(act)
	);

	return AVM1Value::undefinedVal;
}

AVM1_GETTER_TYPE_BODY(AVM1NetStream, AVM1NetStream, BufferLength)
{
	return number_t(_this->stream->getBufferLength());
}

AVM1_GETTER_TYPE_BODY(AVM1NetStream, AVM1NetStream, BufferTime)
{
	return number_t(_this->stream->getBufferTime().toMs());
}

AVM1_GETTER_TYPE_BODY(AVM1NetStream, AVM1NetStream, BytesLoaded)
{
	return number_t(_this->stream->getBytesLoaded());
}

AVM1_GETTER_TYPE_BODY(AVM1NetStream, AVM1NetStream, BytesTotal)
{
	return number_t(_this->stream->getBytesTotal());
}

AVM1_GETTER_TYPE_BODY(AVM1NetStream, AVM1NetStream, Time)
{
	return number_t(_this->stream->getTime().toMs());
}

AVM1_FUNCTION_TYPE_BODY(AVM1NetStream, AVM1NetStream, play)
{
	tiny_string name;
	AVM1_ARG_UNPACK(name);

	_this->play(name);
	return AVM1Value::undefinedVal;
}

AVM1_FUNCTION_TYPE_BODY(AVM1NetStream, AVM1NetStream, pause)
{
	if (args.empty() || args[0].isUndefined())
		_this->togglePause();
	else if (args[0].toBool(act.getSwfVersion()))
		_this->pause(true);
	else
		_this->resume();
	return AVM1Value::undefinedVal;
}

AVM1_FUNCTION_TYPE_BODY(AVM1NetStream, AVM1NetStream, seek)
{
	number_t offset;
	AVM1_ARG_UNPACK(offset);

	_this->seek(TimeSpec::fromFloat(offset), false);
	return AVM1Value::undefinedVal;
}

AVM1_SETTER_TYPE_BODY(AVM1NetStream, AVM1NetStream, BufferTime)
{
	_this->setBufferTime(TimeSpec::fromFloat(value.toNumber(act)));
}
