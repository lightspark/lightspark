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

#include <sstream>

#include "display_object/DisplayObject.h"
#include "gc/context.h"
#include "gc/ptr.h"
#include "gc/resource.h"
#include "scripting/avm1/activation.h"
#include "scripting/avm1/arg_unpack.h"
#include "scripting/avm1/exceptions.h"
#include "scripting/avm1/function.h"
#include "scripting/avm1/object/display_object.h"
#include "scripting/avm1/object/object.h"
#include "scripting/avm1/object/super.h"
#include "scripting/avm1/prop.h"
#include "scripting/avm1/prop_decl.h"
#include "scripting/avm1/runtime.h"
#include "scripting/avm1/scope.h"
#include "scripting/avm1/toplevel/toplevel.h"
#include "scripting/avm1/value.h"
#include "tiny_string.h"
#include "utils/optional.h"

using namespace lightspark;

// Based on Ruffle's `avm1::object::{,Script}Object`.

template<typename F>
void forEachProto(AVM1Activation& act, const AVM1Value& proto, F&& func);

using VecType = std::vector<AVM1Value>;

AVM1Value AVM1Watcher::call
(
	AVM1Activation& activation,
	const tiny_string& name,
	const AVM1Value& oldValue,
	const AVM1Value& newValue,
	const GcPtr<AVM1Object>& _this
) const
{
	return callback->getFunc()->exec
	(
		activation,
		name,
		_this,
		0,
		VecType { name, oldValue, newValue, userData },
		AVM1ExecutionReason::Special,
		callback
	);
}

AVM1Object::AVM1Object(GcContext& ctx, const Optional<AVM1Value>& proto) :
GcResource(ctx),
gcCtx(ctx)
{
	if (proto.hasValue())
		return;

	defineValue
	(
		"__proto__",
		*proto,
		AVM1PropFlags::DontEnum | AVM1PropFlags::DontDelete
	);
}

AVM1Object::AVM1Object
(
	AVM1Activation& act,
	const Optional<AVM1Value>& proto
) : AVM1Object(act.getGcCtx(), proto)
{
}

AVM1Object::AVM1Object(GcContext& ctx, const _NGC<AVM1Object>& proto) :
AVM1Object(ctx, proto.asOpt().transform([](const auto& obj)
{
	auto _obj = const_cast<AVM1Object*>(&obj);
	return makeOptional(AVM1Value(_MGC(_obj)));
}))
{
}

AVM1Object::AVM1Object
(
	AVM1Activation& act,
	const _NGC<AVM1Object>& proto
) : AVM1Object(act.getGcCtx(), proto)
{
}

AVM1Value AVM1Object::getData
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	return properties.getProp
	(
		name,
		activation.isCaseSensitive()
	).transformOr(AVM1Value::undefinedVal, [](const AVM1Prop& prop)
	{
		return prop.getData();
	});
}

void AVM1Object::setData
(
	AVM1Activation& activation,
	const tiny_string& name,
	const AVM1Value& value
)
{
	// TODO: Call watchers.
	auto entry = properties.getEntry
	(
		name,
		activation.isCaseSensitive()
	);

	auto prop = entry->getEntry();
	if (prop.hasValue())
		prop->setData(value);
	else
		entry->insertEntry(AVM1Prop(value, AVM1PropFlags(0)));
}

AVM1Object::GetOwnPropsType AVM1Object::getOwnProps() const
{
	GetOwnPropsType ret;

	for (const auto& pair : properties)
	{
		if (pair.second.isEnumerable())
			ret.emplace_back(pair.first, pair.second.getData());
	}
	return ret;
}

Optional<AVM1Value> AVM1Object::getLocalProp
(
	AVM1Activation& activation,
	const tiny_string& name,
	bool isSlashPath
) const
{
	return properties.getProp
	(
		name,
		activation.isCaseSensitive()
	).filter([&](const AVM1Prop& prop)
	{
		return prop.allowSWFVersion(activation.getSwfVersion());
	}).transform([](const auto& prop)
	{
		return makeOptional(prop.getData());
	});
}

AVM1Value AVM1Object::lookupProp
(
	AVM1Activation& activation,
	const tiny_string& name,
	bool isSlashPath
) const
{
	auto _this = _MGC(this);
	AVM1Value proto(_this);

	if (is<AVM1SuperObject>())
	{
		auto super = as<AVM1SuperObject>();
		_this = super->getThis();
		proto = super->getProto(activation);
	}

	return searchPrototype
	(
		activation,
		proto,
		name,
		_this,
		isSlashPath
	).transformOr(AVM1Value::undefinedVal, [](const auto& pair)
	{
		return pair.first;
	});
}

AVM1Value AVM1Object::getStoredProp
(
	AVM1Activation& act,
	const tiny_string& name
) const
{
	AVM1Value ret = AVM1Value::undefinedVal;
	auto proto = getProto(act);
	forEachProto(act, proto, [&](AVM1Object* proto, uint8_t depth)
	{
		return proto->getLocalProp
		(
			act,
			name,
			true
		).transformOr(true, [&](const auto& value)
		{
			ret = value;
			return false;
		});
	});

	return ret;
}

void AVM1Object::setLocalProp
(
	AVM1Activation& activation,
	const tiny_string& name,
	const AVM1Value& value,
	const GcPtr<AVM1Object>& _this
)
{
	auto entry = properties.getEntry
	(
		name,
		activation.isCaseSensitive()
	);

	auto prop = entry->getEntry();
	if (!prop.hasValue())
	{
		entry->insertEntry(AVM1Prop(value, AVM1PropFlags(0)));
		return;
	}

	prop->setData(value);
	auto setter = prop->getSetter();
	if (setter.isNull())
		return;
	auto exec = setter->as<AVM1Executable>();
	if (exec == nullptr)
		return;
	(void)exec->exec
	(
		activation,
		"[Setter]",
		_this,
		1,
		{ value },
		AVM1ExecutionReason::Special,
		setter
	);
}

void AVM1Object::setProp
(
	AVM1Activation& act,
	const tiny_string& name,
	const AVM1Value& value
)
{
	if (name.empty())
		return;

	auto _this = _MGC(this);
	AVM1Value proto(_this);


	if (is<AVM1SuperObject>())
	{
		auto super = as<AVM1SuperObject>();
		_this = super->getThis();
		proto = super->getProto(act);
	}

	auto _value = value;
	callWatcher(act, name, _value, _this);

	if (hasOwnProp(act, name))
	{
		setLocalProp(act, name, _value, _this);
		return;
	}

	// Before actually inserting a new property, we need to walk the
	// prototype chain for virtual setters.
	for
	(
		auto _proto = proto.as<AVM1Object>();
		!_proto.isNull();
		_proto = _proto->getProto(act).as<AVM1Object>()
	)
	{
		if (!_proto->hasOwnVirtual(act, name))
			continue;
		auto setter = _proto->getSetter(act, name);
		if (setter.isNull())
			return;

		auto exec = setter->as<AVM1Executable>();
		if (exec == nullptr)
			return;
		(void)exec->exec
		(
			act,
			"[Setter]",
			_this,
			1,
			{ _value },
			AVM1ExecutionReason::Special,
			setter
		);
		return;
	}

	setLocalProp(act, name, _value, _this);
}

AVM1Value AVM1Object::callMethod
(
	AVM1Activation& activation,
	const tiny_string& name,
	const std::vector<AVM1Value>& args,
	const AVM1ExecutionReason& reason
) const
{
	auto dispObj = as<DisplayObject>();
	if (dispObj != nullptr && dispObj->isAVM1Removed())
		return AVM1Value::undefinedVal;

	auto _this = _MGC(this);
	auto pair = searchPrototype
	(
		activation,
		_this,
		name,
		_this,
		false
	);

	if (!pair.hasValue() || !pair->first.is<AVM1Object>())
		return AVM1Value::undefinedVal;

	auto method = pair->first.as<AVM1Object>();
	auto exec = method->as<AVM1Executable>();
	if (exec == nullptr)
		return method->call(activation, name, _this, args);

	// NOTE: If the method was found on the object itself, then change
	// `depth` so that it's as if the method was found on the object's
	// prototype.
	auto depth = std::max<uint8_t>(pair->second, 1);
	return exec->exec
	(
		activation,
		name,
		_this,
		depth,
		args,
		reason,
		method
	);
}

NullableGcPtr<AVM1Object> AVM1Object::getGetter
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	return properties.getProp
	(
		name,
		activation.isCaseSensitive()
	).filter([&](const AVM1Prop& prop)
	{
		return prop.allowSWFVersion(activation.getSwfVersion());
	}).transformOr(_NGC<AVM1Object>(), [](const auto& prop)
	{
		return prop.getGetter();
	});
}

NullableGcPtr<AVM1Object> AVM1Object::getSetter
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	return properties.getProp
	(
		name,
		activation.isCaseSensitive()
	).filter([&](const AVM1Prop& prop)
	{
		return prop.allowSWFVersion(activation.getSwfVersion());
	}).transformOr(_NGC<AVM1Object>(), [](const auto& prop)
	{
		return prop.getSetter();
	});
}

GcPtr<AVM1Object> AVM1Object::createBareObject
(
	AVM1Activation& activation,
	const GcPtr<AVM1Object>& _this
) const
{
	auto gcCtx = activation.getGcCtx();
	return NEW_GC_PTR(gcCtx, AVM1Object(gcCtx, _this));
}


bool AVM1Object::deleteProp
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	auto entry = properties.getEntry
	(
		name,
		activation.isCaseSensitive()
	);

	return entry->getEntry().transformOr(false, [&](const auto& prop)
	{
		if (!prop.isDeletable())
			return false;
		(void)entry->removeEntry();
		return true;
	});
}

void AVM1Object::defineValue
(
	const tiny_string& name,
	const AVM1Value& value,
	const AVM1PropFlags& flags
)
{
	(void)properties.insertProp(name, AVM1Prop(value, flags), true);
}

void AVM1Object::setPropFlags
(
	const Optional<tiny_string>& name,
	const AVM1PropFlags& setFlags,
	const AVM1PropFlags& clearFlags
)
{
	auto _setFlags = [&](AVM1Prop& prop)
	{
		auto newFlags = (prop.getFlags() & ~clearFlags) | setFlags;
		prop.setFlags(newFlags);
	};

	if (!name.hasValue())
	{
		auto& props = properties;
		// Change *all* flags.
		//
		// NOTE: This can't be a range for loop because the `operator*()`
		// of `tsl::ordered_map`'s iterator returns a const reference.
		for (auto it = props.begin(); it != props.end(); ++it)
			_setFlags(it.base().value());
		return;
	}

	auto prop = properties.getProp(*name, false);
	if (prop.hasValue())
		_setFlags(*prop);
}

void AVM1Object::addProp
(
	const tiny_string& name,
	const GcPtr<AVM1Object>& getter,
	const NullableGcPtr<AVM1Object>& setter,
	const AVM1PropFlags& flags
)
{
	auto entry = properties.getEntry(name, false);
	auto prop = entry->getEntry();
	if (prop.hasValue())
		prop->setVirtual(getter, setter);
	else
		entry->insertEntry(AVM1Prop(getter, setter, flags));
}

void AVM1Object::addPropWithCase
(
	AVM1Activation& act,
	const tiny_string& name,
	const GcPtr<AVM1Object>& getter,
	const NullableGcPtr<AVM1Object>& setter,
	const AVM1PropFlags& flags
)
{
	auto entry = properties.getEntry(name, act.isCaseSensitive());
	auto prop = entry->getEntry();
	if (prop.hasValue())
		prop->setVirtual(getter, setter);
	else
		entry->insertEntry(AVM1Prop(getter, setter, flags));
}

void AVM1Object::callWatcher
(
	AVM1Activation& activation,
	const tiny_string& name,
	AVM1Value& value,
	const GcPtr<AVM1Object>& _this
) const
{
	auto watcher = watchers.getProp
	(
		name,
		activation.isCaseSensitive()
	);

	if (!watcher.hasValue())
		return;

	auto oldValue = getStoredProp(activation, name);

	try
	{
		value = watcher->call(activation, name, oldValue, value, _this);
	}
	catch (AVM1Value&)
	{
		value = AVM1Value::undefinedVal;
		std::rethrow_exception(std::current_exception());
	}
	catch (...)
	{
		value = AVM1Value::undefinedVal;
	}
}

void AVM1Object::watchProp
(
	AVM1Activation& activation,
	const tiny_string& name,
	const GcPtr<AVM1Object>& callback,
	const AVM1Value& userData
)
{
	watchers.insertProp
	(
		name,
		AVM1Watcher(callback.cast<AVM1FunctionObject>(), userData),
		activation.isCaseSensitive()
	);
}

bool AVM1Object::unwatchProp
(
	AVM1Activation& activation,
	const tiny_string& name
)
{
	return watchers.removeProp
	(
		name,
		activation.isCaseSensitive()
	).hasValue();
}

bool AVM1Object::hasProp
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	if (hasOwnProp(activation, name))
		return true;

	auto proto = getProto(activation).as<AVM1Object>();
	return !proto.isNull() && proto->hasProp(activation, name);
}

bool AVM1Object::hasOwnProp
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	return properties.hasKey(name, activation.isCaseSensitive());
}

bool AVM1Object::hasOwnVirtual
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	return properties.getProp
	(
		name,
		activation.isCaseSensitive()
	).transformOr(false, [&](const AVM1Prop& prop)
	{
		return
		(
			prop.isVirtual() &&
			prop.allowSWFVersion(activation.getSwfVersion())
		);
	});
}

bool AVM1Object::isPropEnumerable
(
	AVM1Activation& activation,
	const tiny_string& name
) const
{
	return properties.getProp
	(
		name,
		activation.isCaseSensitive()
	).transformOr(false, [&](const AVM1Prop& prop)
	{
		return prop.isEnumerable();
	});
}

AVM1Object::GetKeysType AVM1Object::getKeys
(
	AVM1Activation& activation,
	bool includeHidden
) const
{
	auto protoKeys = getProto(activation).visit(makeVisitor
	(
		[&](const GcPtr<AVM1Object>& proto)
		{
			return proto->getKeys(activation, includeHidden);
		},
		[](const auto&) { return GetKeysType(); }
	));

	GetKeysType ret;

	// Our prototype's keys come first.
	for (const auto& key : protoKeys)
	{
		#ifdef USE_STRING_ID
		auto sys = activation.getSys();
		const auto& _key = sys->getStringFromUniqueId(key);
		#else
		const auto& _key = key;
		#endif
		if (!hasOwnProp(activation, _key))
			ret.push_back(key);
	}

	// Then our own keys.
	for (const auto& pair : properties)
	{
		if (includeHidden || pair.second.isEnumerable())
			ret.push_back(pair.first);
	}

	return ret;
}

bool AVM1Object::isInstanceOf
(
	AVM1Activation& activation,
	const GcPtr<AVM1Object>& ctor,
	const GcPtr<AVM1Object>& prototype
) const
{
	std::vector<_GC<AVM1Object>> protoStack;
	auto popProto = [&]() -> _NGC<AVM1Object>
	{
		if (protoStack.empty())
			return NullGc;

		auto proto = protoStack.back();
		protoStack.pop_back();
		return proto;
	};

	auto pushProto = [&](const AVM1Value& proto)
	{
		proto.visit(makeVisitor
		(
			[&](const _GC<AVM1Object>& proto)
			{
				protoStack.push_back(proto);
			},
			[](const auto&) {}
		));
	};

	pushProto(getProto(activation));

	for (auto proto = popProto(); !proto.isNull(); proto = popProto())
	{
		if (proto == prototype)
			return true;

		pushProto(proto->getProto(activation));

		if (activation.getSwfVersion() < 7)
			continue;

		for (const auto& iface : proto->getInterfaces())
		{
			if (iface == ctor)
				return true;

			pushProto(iface->getProp(activation, "prototype"));
		}
	}

	return false;
}

const DisplayObject* AVM1Object::asDispObj() const
{
	auto obj = as<AVM1DisplayObject>();
	return obj != nullptr ? &obj->getDispObj() : nullptr;
}

DisplayObject* AVM1Object::asDispObj()
{
	auto obj = as<AVM1DisplayObject>();
	return obj != nullptr ? &obj->getDispObj() : nullptr;
}

const AVM1Executable* AVM1Object::asExec() const
{
	auto func = as<AVM1FunctionObject>();
	return func != nullptr ? func->getFunc().getPtr() : nullptr;
}

AVM1Executable* AVM1Object::asExec()
{
	auto func = as<AVM1FunctionObject>();
	return func != nullptr ? func->getFunc().getPtr() : nullptr;
}

bool AVM1Object::isPrototypeOf
(
	AVM1Activation& act,
	const GcPtr<AVM1Object>& other
) const
{
	auto proto = other->getProtoObj(act);
	for (; !proto.isNull(); proto = proto->getProtoObj(act))
	{
		if (proto == this)
			return true;
	}

	return false;
}

ssize_t AVM1Object::getLength(AVM1Activation& activation) const
{
	return getData(activation, "length").toInt32(activation);
}

void AVM1Object::setLength(AVM1Activation& activation, ssize_t length)
{
	int32_t size = length;
	setData(activation, "length", number_t(size));
}

bool AVM1Object::hasElement(AVM1Activation& activation, ssize_t idx) const
{
	auto idxStr = (std::stringstream() << idx).str();
	return hasOwnProp(activation, idxStr);
}

AVM1Value AVM1Object::getElement(AVM1Activation& activation, ssize_t idx) const
{
	auto idxStr = (std::stringstream() << idx).str();
	return getData(activation, idxStr);
}

void AVM1Object::setElement
(
	AVM1Activation& activation,
	ssize_t idx,
	const AVM1Value& value
)
{
	auto idxStr = (std::stringstream() << idx).str();
	return setData(activation, idxStr, value);
}

bool AVM1Object::deleteElement(AVM1Activation& activation, ssize_t idx)
{
	auto idxStr = (std::stringstream() << idx).str();
	return deleteProp(activation, idxStr);
}

template<typename F>
void forEachProto(AVM1Activation& act, const AVM1Value& proto, F&& func)
{
	using ExceptionType = AVM1Exception::Type;

	auto _proto = proto.as<AVM1Object>();
	for
	(
		uint8_t depth = 0;
		!_proto.isNull();
		++depth, _proto = _proto->getProtoObj(act)
	)
	{
		if (depth == 255)
			throw AVM1Exception(ExceptionType::MaxPrototypeRecursion);

		if (!func(_proto.getPtr(), depth))
			break;
	}
}

namespace lightspark
{

Optional<std::pair<AVM1Value, uint8_t>> searchPrototype
(
	AVM1Activation& activation,
	const AVM1Value& proto,
	const tiny_string& name,
	const GcPtr<AVM1Object>& _this,
	bool isSlashPath
)
{
	auto tryCallGetter = [&](AVM1Object* proto) -> Optional<AVM1Value>
	{
		auto getter = proto->getGetter(activation, name);
		if (getter.isNull())
			return {};

		auto exec = getter->as<AVM1Executable>();
		if (exec == nullptr)
			return {};

		try
		{
			return exec->exec
			(
				activation,
				"[Getter]",
				_this,
				1,
				{},
				AVM1ExecutionReason::Special,
				getter
			);
		}
		catch (AVM1Value& e)
		{
			std::rethrow_exception(std::current_exception());
		}
		catch (...)
		{
			return AVM1Value::undefinedVal;
		}
	};

	Optional<std::pair<AVM1Value, uint8_t>> ret;
	forEachProto(activation, proto, [&](AVM1Object* proto, uint8_t depth)
	{
		return tryCallGetter(proto).orElse([&]
		{
			return proto->getLocalProp(activation, name, isSlashPath);
		}).transformOr(true, [&](const auto& value)
		{
			ret = std::make_pair(value, depth);
			return false;
		});
	});

	return ret.orElse([&]() -> decltype(ret)
	{
		using PairType = std::pair<AVM1Value, uint8_t>;
		auto resolve = findResolveMethod(activation, proto);
		if (resolve.isNull())
			return nullOpt;

		return PairType(resolve->call
		(
			activation,
			"__resolve",
			_this,
			VecType { name }
		), 0);
	});
}

NullableGcPtr<AVM1Object> findResolveMethod
(
	AVM1Activation& activation,
	const AVM1Value& proto
)
{
	_NGC<AVM1Object> ret;
	forEachProto(activation, proto, [&](AVM1Object* proto, uint8_t depth)
	{
		return proto->getLocalProp
		(
			activation,
			"__resolve",
			false
		).transformOr(true, [&](const AVM1Value& value)
		{
			ret = value.as<AVM1Object>();
			return false;
		});
	});

	return ret;
}

}

constexpr auto declFlags =
(
	AVM1PropFlags::DontEnum |
	AVM1PropFlags::DontDelete
);

constexpr auto declFlagsRO = declFlags | AVM1PropFlags::ReadOnly;
constexpr auto declFlagsV6 = declFlags | AVM1PropFlags::Version6;


static constexpr auto protoDecls =
{
	AVM1Decl("addProperty", AVM1Object::addProperty, declFlagsV6),
	AVM1Decl("hasOwnProperty", AVM1Object::hasOwnProperty, declFlagsV6),
	AVM1Decl("isPropertyEnumerable", AVM1Object::isPropertyEnumerable, declFlagsV6),
	AVM1Decl("isPrototypeOf", AVM1Object::isPrototypeOf, declFlagsV6),
	AVM1Decl("toString", AVM1Object::toString, declFlags),
	AVM1Decl("valueOf", AVM1Object::valueOf, declFlags),
	AVM1Decl("watch", AVM1Object::watch, declFlagsV6),
	AVM1Decl("unwatch", AVM1Object::unwatch, declFlagsV6)
};

static constexpr auto objDecls =
{
	AVM1Decl("registerClass", AVM1Object::registerClass, declFlagsRO)
};

GcPtr<AVM1SystemClass> AVM1Object::createClass(AVM1DeclContext& ctx)
{
	auto _class = ctx.makeNativeClassWithProto
	(
		ctor,
		AVM1FunctionObject::function,
		ctx.getObjectProto()
	);

	ctx.definePropsOn(_class->proto, protoDecls);
	ctx.definePropsOn(_class->ctor, objDecls);
	return _class;
}

AVM1_FUNCTION_BODY(AVM1Object, ctor)
{
	if (args.empty() || args[0].isNullOrUndefined())
		return _this;
	return args[0].toObject(act);
}

AVM1_FUNCTION_BODY(AVM1Object, object)
{
	auto& gcCtx = act.getGcCtx();
	if (args.empty() || args[0].isNullOrUndefined())
		return NEW_GC_PTR(gcCtx, AVM1Object(gcCtx));
	return args[0].toObject(act);
}

AVM1_FUNCTION_BODY(AVM1Object, addProperty)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);

	tiny_string name;
	AVM1_ARG_CHECK_RET(unpacker(name), false);

	_NGC<AVM1Object> getter;
	_NGC<AVM1Object> setter;
	unpacker.withStrict()(getter)(setter);

	if (getter.isNull() || name.empty())
		return false;
	if (setter.isNull() && !unpacker.at(1).isNull())
		return false;

	constexpr auto readOnly = AVM1PropFlags::ReadOnly;
	_this->addPropWithCase
	(
		act,
		name,
		_MGC(getter),
		setter,
		setter.isNull() ? readOnly : AVM1PropFlags(0)
	);
	return true;
}

AVM1_FUNCTION_BODY(AVM1Object, hasOwnProperty)
{
	tiny_string name;
	AVM1_ARG_UNPACK_NAMED(unpacker);
	return unpacker(name).isValid() && _this->hasOwnProp(act, name);
}

AVM1_FUNCTION_BODY(AVM1Object, isPropertyEnumerable)
{
	tiny_string name;
	AVM1_ARG_CHECK_RET(AVM1_ARG_UNPACK(name), false);
	return _this->isPropEnumerable(act, name);
}

AVM1_FUNCTION_BODY(AVM1Object, isPrototypeOf)
{
	NullableGcPtr<AVM1Object> obj;
	AVM1_ARG_UNPACK_NAMED(unpacker);
	return unpacker(obj).isValid() && _this->isPrototypeOf(act, obj);
}

AVM1_FUNCTION_BODY(AVM1Object, toString)
{
	return
	(
		_this->is<AVM1Executable>() ?
		"[type Function]" :
		"[object Object]"
	);
}

AVM1_FUNCTION_BODY(AVM1Object, valueOf)
{
	return _this;
}

AVM1_FUNCTION_BODY(AVM1Object, registerClass)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);

	if (args.size() < 2)
		return false;

	tiny_string className;
	_NGC<AVM1FunctionObject> ctor;
	unpacker(className).withStrict()(ctor);

	if (ctor.isNull() && !unpacker.at(1).isNullOrUndefined())
		return false;

	auto swfVersion = act.getBaseClip().getSwfVersion();
	act.getCtx().registerCtor(swfVersion, className, ctor);
	return true;
}

AVM1_FUNCTION_BODY(AVM1Object, watch)
{
	AVM1_ARG_UNPACK_NAMED(unpacker);

	tiny_string name;
	AVM1_ARG_CHECK_RET(unpacker(name), false);

	_NGC<AVM1FunctionObject> callback;
	AVM1Value userData;
	unpacker(callback)(userData);

	if (callback.isNull())
		return false;

	_this->watchProp(act, name, _MGC(callback), userData);
	return true;
}

AVM1_FUNCTION_BODY(AVM1Object, unwatch)
{
	tiny_string name;
	AVM1_ARG_UNPACK_NAMED(unpacker);

	if (!unpacker(name).isValid())
		return false;
	return _this->unwatchProp(act, name);
}
