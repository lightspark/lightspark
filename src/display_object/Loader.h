/**************************************************************************
    Lightspark, a free flash player implementation

    Copyright (C) 2009-2013  Alessandro Pignotti (a.pignotti@sssup.it)
    Copyright (C) 2024, 2026  mr b0nk 500 (b0nk@b0nk.xyz)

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

#ifndef DISPLAY_OBJECT_LOADER_H
#define DISPLAY_OBJECT_LOADER_H 1

#include <list>

#include "backends/netutils.h"
#include "display_object/DisplayObjectContainer.h"
#include "display_object/InteractiveObject.h"
#include "gc/ptr.h"
#include "interfaces/backends/netutils.h"
#include "smartrefs.h"
#include "utils/span.h"

namespace lightspark
{

class AVM1Activation;
class AVM1MovieClipLoader;
class AVM1MovieClipRef;
class ApplicationDomain;
class LoaderContext;
class LoaderInfo;
class ParseThread;
class SWFMovie;
class SecurityDomain;
class URLRequest;
class tiny_string;

class LoaderData
{
public:
	enum class Type
	{
		AVM1,
		AVM2,
	};
private:
	Type type;
protected:
	LoaderData(const Type& _type) : type(_type) {}
public:
	LoaderData() = delete;
	virtual ~LoaderData() {}
	const Type& getType() const { return type; }
	bool isAVM1() const { return type == Type::AVM1; }
	bool isAVM2() const { return type == Type::AVM2; }
	template<typename V>
	auto visit(V&& visitor) const;
};

class AVM1LoaderData : public LoaderData
{
private:
	AVM1Activation& act;
	_GC<AVM1MovieClipRef> target;
	_NGC<AVM1MovieClipLoader> broadcaster;
public:
	AVM1LoaderData
	(
		AVM1Activation& _act,
		_GC<AVM1MovieClipRef> _target,
		_NGC<AVM1MovieClipLoader> _broadcaster
	) :
	LoaderData(Type::AVM1),
	act(_act),
	target(_target),
	broadcaster(_broadcaster) {}


	AVM1Activation& getAct() { return act; }
	AVM1Activation& getAct() const { return act; }
	_GC<AVM1MovieClipRef> getTarget() const { return target; }
	_NGC<AVM1MovieClipLoader> getBroadcaster() const { return broadcaster; }
};

class ASLoaderData : public LoaderData
{
private:
	_R<LoaderInfo> loaderInfo;
	_NR<LoaderContext> context;
	_R<ApplicationDomain> defaultDomain;
	_R<SecurityDomain> secDomain;
public:
	ASLoaderData
	(
		_R<LoaderInfo> _loaderInfo,
		_NR<LoaderContext> _context,
		_R<ApplicationDomain> domain,
		_R<SecurityDomain> _secDomain
	);

	_R<LoaderInfo> getLoaderInfo() const;
	_NR<LoaderContext> getContext() const;
	_R<ApplicationDomain> getDefaultDomain() const;
	_R<SecurityDomain> getSecDomain() const;
};

template<typename V>
auto LoaderData::visit(V&& visitor) const
{
	using AVM1Loader = AVM1LoaderData;
	using ASLoader = ASLoaderData;
	switch (getType())
	{
		case Type::AVM1: return visitor(static_cast<const AVM1Loader&>(*this));
		case Type::AVM2: return visitor(static_cast<const ASLoader&>(*this));
	}
}

class LoaderThread : public DownloaderThreadBase
{
private:
	Span<uint8_t> bytes;
	Loader& loader;
	LoaderData& data;
	bool isBytes;

	std::streambuf* getStreamBuf();
public:
	void jobFence() override;
	void execute() override;
	LoaderThread
	(
		const URLRequest& request,
		Loader& _loader,
		LoaderData& _data
	);

	LoaderThread
	(
		Span<uint8_t> _bytes,
		Loader& _loader,
		LoaderData& _data
	);

	const Loader& getLoader() const { return loader; }
};

class Loader :
public InteractiveObject,
public DisplayObjectContainer,
public IDownloaderThreadListener
{
public:
	enum class LoadStatus
	{
		Start,
		Started,
		Opened,
		Progressing,
		DownloadDone,
		InitSent,
		Complete,
	};
private:
	SWFMovie& movie;
	mutable Mutex mutex;
	DisplayObject* content;
	LoadStatus loadStatus;
	ParseThread* parseThread;
	std::streambuf* streamBuf;
	URLInfo url;
	bool loaded;
	bool allowCodeImport;
	// There can be multiple jobs, one active and aborted ones
	// that have not yet terminated
	std::list<IThreadJob*> jobs;

	/*
	 * sendInit should be called with the spinlock held
	 */
	void sendInit(LoaderData& loaderData);
	void checkSendComplete(LoaderData& loaderData);
	bool checkSecurityDomain(LoaderData& loaderData);
public:
	Loader(SystemState* sys, SWFMovie& _movie);
	~Loader();
	void parseData(LoaderData& loaderData, std::streambuf* _streamBuf);
	void setOpened
	(
		LoaderData& loaderData,
		bool fromBytes,
		size_t bytesTotal
	);

	void setComplete(LoaderData& loaderData);
	void onStart(LoaderData& loaderData);
	void onProgress
	(
		LoaderData& loaderData,
		size_t bytesLoaded,
		size_t bytesTotal
	);

	void onComplete
	(
		LoaderData& loaderData,
		uint16_t _status,
		bool redirected
	);

	void onError
	(
		const LoaderData& loaderData,
		const tiny_string& msg = "",
		const tiny_string& errorCode = "LoadNeverCompleted",
		uint16_t _status = 0,
		bool redirected = false
	);

	void onSecError(LoaderData& loaderData, const tiny_string& msg = "");
	bool clipLoaded(LoaderData& loaderData);
	void threadFinished(IThreadJob* job) override;
	void close();
	void load(const URLRequest& req, LoaderData& data);
	void loadBytes(Span<uint8_t> bytes, ASLoaderData& ctx);
	void setContent(LoaderData& loaderData, DisplayObject& obj);
	DisplayObject* getContent() const { return content; }
	bool allowLoadingSWF() { return allowCodeImport; }
	void unload(LoaderData& loaderData);
	InteractiveObject* AVM1getMouseTarget
	(
		const Vector2Twips& globalPoint,
		const Vector2Twips& localPoint,
		bool requiresButtonMode
	) const override;

	AVM2MouseTarget AVM2getMouseTarget
	(
		const Vector2Twips& globalPoint,
		const Vector2Twips& localPoint,
		bool requiresButtonMode
	) const override;
};

}
#endif /* DISPLAY_OBJECT_LOADER_H */
