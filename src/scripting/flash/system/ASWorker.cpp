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

#include "scripting/flash/system/ASWorker.h"
#include "scripting/flash/system/flashsystem.h"
#include "scripting/flash/system/messagechannel.h"
#include "scripting/flash/display/RootMovieClip.h"
#include "scripting/flash/display/Stage.h"
#include "scripting/flash/display/Loader.h"
#include "scripting/flash/display/LoaderInfo.h"
#include "scripting/flash/errors/flasherrors.h"
#include "scripting/flash/utils/ByteArray.h"
#include "scripting/flash/system/ApplicationDomain.h"
#include "scripting/toplevel/IFunction.h"
#include "scripting/toplevel/toplevel.h"
#include "scripting/avm1/scope.h"
#include "scripting/abc.h"
#include "scripting/argconv.h"
#include "parsing/tags.h"
#include "parsing/streams.h"
#include "compat.h"

using namespace lightspark;

extern uint32_t asClassCount;
ASWorker::ASWorker(SystemState* s)
	:EventDispatcher(this,nullptr)
	,loader(nullptr)
	,parser(nullptr)
	,giveAppPrivileges(false)
	,started(false)
	,inShutdown(false)
	,inFinalize(false)
	,inGC(false)
	,gcStart(nullptr)
	,gcEnd(nullptr)
	,stage(nullptr)
	,freelist(new asfreelist[asClassCount])
	,freelist_template(new asfreelist[asClassCount])
	,currentCallContext(nullptr)
	,cur_recursion(0)
	,AVM1_cur_recursion_function(0)
	,AVM1_cur_recursion_internal(0)
	,isPrimordial(true)
	,state("running")
	,nativeExtensionCallCount(0)
{
	subtype = SUBTYPE_WORKER;
	setSystemState(s);
	// TODO: it seems that AIR applications have a higher default value for max_recursion
	// I haven't found any documentation about that, so we just set it to a value that seems to work...
	limits.max_recursion = s->flashMode == SystemState::AIR ? 2048 : 256;
	limits.script_timeout = 20;
	stacktrace = new stacktrace_entry[limits.max_recursion];
	last_garbagecollection = compat_msectiming();
}

ASWorker::ASWorker(Class_base* c)
	:EventDispatcher(c->getSystemState()->worker,c)
	,loader(nullptr)
	,parser(nullptr)
	,giveAppPrivileges(false)
	,started(false)
	,inShutdown(false)
	,inFinalize(false)
	,inGC(false)
	,gcStart(nullptr)
	,gcEnd(nullptr)
	,stage(nullptr)
	,freelist(new asfreelist[asClassCount])
	,freelist_template(new asfreelist[asClassCount])
	,currentCallContext(nullptr)
	,cur_recursion(0)
	,AVM1_cur_recursion_function(0)
	,AVM1_cur_recursion_internal(0)
	,isPrimordial(false)
	,state("new")
	,nativeExtensionCallCount(0)
{
	subtype = SUBTYPE_WORKER;
	// TODO: it seems that AIR applications have a higher default value for max_recursion
	// I haven't found any documentation about that, so we just set it to a value that seems to work...
	limits.max_recursion = c->getSystemState()->flashMode == SystemState::AIR ? 2048 : 256;
	limits.script_timeout = 20;
	stacktrace = new stacktrace_entry[limits.max_recursion];
	loader = Class<Loader>::getInstanceS(this);
	loader->addStoredMember();
	last_garbagecollection = compat_msectiming();
}

ASWorker::ASWorker(ASWorker* wrk, Class_base* c)
	:EventDispatcher(wrk,c)
	,loader(nullptr)
	,parser(nullptr)
	,giveAppPrivileges(false)
	,started(false)
	,inShutdown(false)
	,inFinalize(false)
	,inGC(false)
	,gcStart(nullptr)
	,gcEnd(nullptr)
	,stage(nullptr)
	,freelist(new asfreelist[asClassCount])
	,freelist_template(new asfreelist[asClassCount])
	,currentCallContext(nullptr)
	,cur_recursion(0)
	,AVM1_cur_recursion_function(0)
	,AVM1_cur_recursion_internal(0)
	,isPrimordial(false)
	,state("new")
	,nativeExtensionCallCount(0)
{
	subtype = SUBTYPE_WORKER;
	// TODO: it seems that AIR applications have a higher default value for max_recursion
	// I haven't found any documentation about that, so we just set it to a value that seems to work...
	limits.max_recursion = c->getSystemState()->flashMode == SystemState::AIR ? 2048 : 256;
	limits.script_timeout = 20;
	stacktrace = new stacktrace_entry[limits.max_recursion];
	loader = Class<Loader>::getInstanceS(this);
	loader->addStoredMember();
	last_garbagecollection = compat_msectiming();
}

void ASWorker::finalize()
{
	if (inFinalize)
		return;
	inFinalize=true;
	avm1ClassConstructorsCaseSensitive.clear();
	avm1ClassConstructorsCaseInsensitive.clear();
	if (!this->preparedforshutdown)
		this->prepareShutdown();
	protoypeMap.clear();
	// remove all references to freelists
	for (auto it = constantrefs.begin(); it != constantrefs.end(); it++)
	{
		(*it)->prepareShutdown();
	}
	if (inShutdown)
		return;
	while (ASObject* o = freelist_activationobject.getObjectFromFreeList())
	{
		delete o;
	}
	while (ASObject* o = freelist_asobject.getObjectFromFreeList())
	{
		delete o;
	}

	processGarbageCollection(true);
	if (!isPrimordial)
	{
		threadAborting = true;
		parsemutex.lock();
		if (parser)
			parser->threadAborting = true;
		parsemutex.unlock();
		threadAbort();
		sem_event_cond.signal();
		started = false;
		if (rootClip)
		{
			for(auto it = rootClip->applicationDomain->customClasses.begin(); it != rootClip->applicationDomain->customClasses.end(); ++it)
				it->second->finalize();
			for(auto it = rootClip->applicationDomain->templates.begin(); it != rootClip->applicationDomain->templates.end(); ++it)
				it->second->finalize();
			for(auto i = rootClip->applicationDomain->customClasses.begin(); i != rootClip->applicationDomain->customClasses.end(); ++i)
				i->second->decRef();
			for(auto i = rootClip->applicationDomain->templates.begin(); i != rootClip->applicationDomain->templates.end(); ++i)
				i->second->decRef();
			rootClip->applicationDomain->customClasses.clear();
			rootClip.reset();
		}
		for(size_t i=0;i<contexts.size();++i)
		{
			delete contexts[i];
		}
	}
	constantrefs.erase(stage);
	if (!this->isPrimordial)
	{
		stage->setConstant(false);
		stage->resetRefCount();
		stage->destruct();
		stage->finalize();
		stage->decRef();
		stage=nullptr;
	}
	else
	{
		stage->destruct();
		stage->finalize();
		stage=nullptr;
	}
	destroyContents();
	if (loader)
		loader->removeStoredMember();
	loader=nullptr;
	swf.reset();
	rootClip.reset();
	EventDispatcher::finalize();
	constantrefs.erase(this);
	ASObject* ogc = this->gcStart;
	while (ogc)
	{
		ogc->prepareShutdown();
		ogc=ogc->gcNext;
	}
	// remove all references to variables as they might point to other constant reffed objects
	for (auto it = constantrefs.begin(); it != constantrefs.end(); it++)
	{
		(*it)->resetStoredMemberCount();
		(*it)->resetStoredMemberCountStatic();
		(*it)->resetRefCount();
		(*it)->destruct();
		(*it)->finalize();
	}
	processGarbageCollection(true);
	inShutdown=true;
	if (getWorker()==this)
		setTLSWorker(nullptr);
	if (stacktrace)
		delete[] stacktrace;
	stacktrace=nullptr;
	if (freelist)
		delete[] freelist;
	freelist=nullptr;
	if (freelist_template)
		delete[] freelist_template;
	freelist_template=nullptr;
	// destruct all constant refs
	auto it = constantrefs.begin();
	while (it != constantrefs.end())
	{
		ASObject* o = (*it);
		if (o->is<ASWorker>()
				|| o == getSystemState()->stage
				|| o == getSystemState()->workerDomain
				|| o == getSystemState()->mainClip
				|| o == getSystemState()->systemDomain
				|| o == getSystemState()->getObjectClassRef()
				)
		{
			// these will be deleted later
			it++;
			continue;
		}
		it = constantrefs.erase(it);
		delete o;
	}
	constantrefs.clear();
}

void ASWorker::prepareShutdown()
{
	if(preparedforshutdown)
		return;
	parsemutex.lock();
	EventDispatcher::prepareShutdown();
	if (rootClip)
	{
		for(auto it = rootClip->applicationDomain->customClasses.begin(); it != rootClip->applicationDomain->customClasses.end(); ++it)
			it->second->prepareShutdown();
		for(auto it = rootClip->applicationDomain->templates.begin(); it != rootClip->applicationDomain->templates.end(); ++it)
			it->second->prepareShutdown();
		rootClip->prepareShutdown();
	}
	if (loader)
		loader->prepareShutdown();
	if (swf)
		swf->prepareShutdown();
	if (stage)
		stage->prepareShutdown();
	ASObject* ogc = this->gcStart;
	while (ogc)
	{
		assert(ogc);
		ogc->prepareShutdown();
		ogc = ogc->gcNext;
	}
	parsemutex.unlock();
}

Prototype* ASWorker::getClassPrototype(const Class_base* cls)
{
	auto it = protoypeMap.find(cls);
	if (it == protoypeMap.end())
	{
		if (inFinalize)
			return nullptr;
		Prototype* p = cls->prototype->clonePrototype(this);
		it = protoypeMap.insert(make_pair(cls,_MR(p))).first;
	}
	return it->second.getPtr();
}

void ASWorker::sinit(Class_base* c)
{
	CLASS_SETUP(c, EventDispatcher, _constructorNotInstantiatable, CLASS_SEALED | CLASS_FINAL);
	c->setDeclaredMethodByQName("current","",c->getSystemState()->getBuiltinFunction(_getCurrent,0,Class<ASWorker>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,false);
	c->setDeclaredMethodByQName("getSharedProperty","",c->getSystemState()->getBuiltinFunction(getSharedProperty,1,Class<ASObject>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("isSupported","",c->getSystemState()->getBuiltinFunction(isSupported,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),GETTER_METHOD,false);
	REGISTER_GETTER_RESULTTYPE(c, isPrimordial,Boolean);
	REGISTER_GETTER_RESULTTYPE(c, state,ASString);
	c->setDeclaredMethodByQName("addEventListener","",c->getSystemState()->getBuiltinFunction(_addEventListener),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("createMessageChannel","",c->getSystemState()->getBuiltinFunction(createMessageChannel,1,Class<MessageChannel>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("removeEventListener","",c->getSystemState()->getBuiltinFunction(_removeEventListener),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("setSharedProperty","",c->getSystemState()->getBuiltinFunction(setSharedProperty),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("start","",c->getSystemState()->getBuiltinFunction(start),NORMAL_METHOD,true);
	c->setDeclaredMethodByQName("terminate","",c->getSystemState()->getBuiltinFunction(terminate,0,Class<Boolean>::getClassUninitialized(c->getSystemState())),NORMAL_METHOD,true);
}

void ASWorker::fillStackTrace(StackTraceList& strace)
{
	for (uint32_t i = cur_recursion; i > 0; i--)
	{
		Class_base* c = nullptr;
		if (asAtomHandler::isAccessible(stacktrace[i-1].object))
			c = asAtomHandler::getClass(stacktrace[i-1].object,getSystemState());
		SyntheticFunction* f = stacktrace[i-1].function;
		stacktrace_string_entry e;
		e.clsname = c ? c->getQualifiedClassNameID() : (uint32_t)BUILTIN_STRINGS::EMPTY;
		e.function = f->functionname;
		e.init = (uint32_t)BUILTIN_STRINGS::EMPTY;
		if (f->isScriptInit() && !f->inClass)
			e.init = BUILTIN_STRINGS::STRING_INIT;
		else if (f->isClassInit())
			e.init = getSystemState()->getUniqueStringId("cinit");
		else if (f->inClass && f->isStatic && f->functionname != BUILTIN_STRINGS::EMPTY)
			e.init = UINT32_MAX; // indicates static class method
		else if (f->isFromNewFunction())
			e.clsname=BUILTIN_STRINGS::EMPTY;
		e.isGetter=f->isGetter;
		e.isSetter=f->isSetter;
		e.ns = f->namespaceNameID;
		e.methodnumber = f->getMethodNumber();
		strace.push_back(e);
	}
}

tiny_string ASWorker::getStackTraceString(SystemState* sys,const StackTraceList& strace, ASObject* error, bool uncaughtException)
{
	tiny_string ret;
	if (error)
	{
		ret = error->toString();
	}
	for (auto it = strace.begin(); it != strace.end(); it++)
	{
		ret += "\n\tat ";
		ret += sys->getStringFromUniqueId((*it).clsname);
		if ((*it).init != BUILTIN_STRINGS::EMPTY)
		{
			ret += "$";
			if ((*it).init != UINT32_MAX)
				ret += sys->getStringFromUniqueId((*it).init);
		}
		if ((*it).function != BUILTIN_STRINGS::EMPTY)
		{
			if ((*it).clsname != BUILTIN_STRINGS::EMPTY)
				ret += "/";
			if ((it)->isGetter)
				ret +="get ";
			if ((it)->isSetter)
				ret += "set ";
			if ((it)->ns != BUILTIN_STRINGS::EMPTY)
			{
				ret += sys->getStringFromUniqueId((*it).ns);
				ret +="::";
			}
			ret += sys->getStringFromUniqueId((*it).function);
		}
		else if((*it).methodnumber != UINT32_MAX)
		{
			char buf[100];
			sprintf(buf,"MethodInfo-%i",(*it).methodnumber);
			ret += buf;
		}

		ret += "()";
		if (sys->use_testrunner_date && !uncaughtException
			&& (*it).clsname==BUILTIN_STRINGS::STRING_GLOBAL
			&& (*it).init==BUILTIN_STRINGS::STRING_INIT)
		{
			// for some reason ruffle adds this (adobe doesn't) when we are at a scriptinit function.
			// So we do the same if we are in the testrunner
			ret +=" [TU=]";
		}
	}
	return ret;
}

void ASWorker::AVM1registerTagClass(uint32_t nameID, IFunction* theClassConstructor)
{
	unordered_map<uint32_t,IFunction*>* m = AVM1isCaseSensitive() ? &avm1ClassConstructorsCaseSensitive :&avm1ClassConstructorsCaseInsensitive;
	m->erase(nameID);
	if (theClassConstructor)
	{
		if (theClassConstructor->is<AVM1Function>())
			theClassConstructor->as<AVM1Function>()->getClip()->setRefConstant();
		theClassConstructor->setRefConstant();
		m->insert(make_pair(nameID,theClassConstructor));
	}
}
AVM1Function* ASWorker::AVM1getClassConstructor(DisplayObject* d)
{
	uint32_t nameID = d->name;
	if (d->getTagID() != UINT32_MAX)
	{
		DictionaryTag* t = d->loadedFrom->dictionaryLookup(d->getTagID());
		if (t)
			nameID =t->nameID;
	}
	unordered_map<uint32_t,IFunction*>* m = d->loadedFrom->version >= 7 ? &avm1ClassConstructorsCaseSensitive :&avm1ClassConstructorsCaseInsensitive;
	auto it = m->find(nameID);
	return it != m->end() && it->second->is<AVM1Function>() ? it->second->as<AVM1Function>() : nullptr;
}

void ASWorker::throwStackOverflow()
{
	createError<StackOverflowError>(this,kStackOverflowError);
}

void ASWorker::execute()
{
	setTLSWorker(this);

	streambuf *sbuf = new bytes_buf(swf->bytes,swf->getLength());
	istream s(sbuf);
	parsemutex.lock();
	parser = new ParseThread(s,_MR(Class<ApplicationDomain>::getInstanceS(this,_MR(getSystemState()->systemDomain))),getSystemState()->mainClip->securityDomain,loader,"");
	parser->setForBackgroundWorker(swf->getLength());

	parsemutex.unlock();
	getSystemState()->addWorker(this);
	this->incRef();
	getVm(getSystemState())->addEvent(_MR(this),_MR(Class<Event>::getInstanceS(getInstanceWorker(),"workerState")),true);
	if (!this->threadAborting)
	{
		LOG(LOG_INFO,"start worker "<<this->toDebugString()<<" "<<this->isPrimordial<<" "<<this);
		parser->execute();
	}
	parsemutex.lock();
	delete parser;
	parser = nullptr;
	parsemutex.unlock();
	if (swf)
	{
		swf->objfreelist=nullptr;
		swf.reset();
	}
	while (true)
	{
		event_queue_mutex.lock();
		while(events_queue.empty() && !this->threadAborting)
			sem_event_cond.wait(event_queue_mutex);
		processGarbageCollection(false);
		if (this->threadAborting)
		{
			if(events_queue.empty())
			{
				event_queue_mutex.unlock();
				break;
			}
		}

		EventDispatcher* dispatcher=events_queue.front().first.getPtr();
		_R<Event> e=events_queue.front().second;
		events_queue.pop_front();

		event_queue_mutex.unlock();
		try
		{
			//LOG(LOG_INFO,"worker handle event:"<<e->type);
			if (dispatcher)
			{
				dispatcher->incRef();
				dispatcher->addStoredMember();
				dispatcher->handleEvent(e);
				dispatcher->afterHandleEvent(e.getPtr());
				dispatcher->removeStoredMember();
			}
			else
				handleInternalEvent(e.getPtr());

			processGarbageCollection(false);
		}
		catch(LightsparkException& e)
		{
			LOG(LOG_ERROR,"Error in worker " << e.cause);
			getSystemState()->setError(e.cause);
			threadAborting = true;
		}
		catch(ASObject*& e)
		{
			StackTraceList stacktrace;
			fillStackTrace(stacktrace);

			if(e->getClass())
				LOG(LOG_ERROR,"Unhandled ActionScript exception in worker " << e->toString());
			else
				LOG(LOG_ERROR,"Unhandled ActionScript exception in worker (no type)");
			if (e->is<ASError>())
			{
				LOG(LOG_ERROR,"Unhandled ActionScript exception in worker " << e->as<ASError>()->getStackTraceString());
				if (getSystemState()->ignoreUnhandledExceptions)
					return;
				getSystemState()->setError(e->as<ASError>()->getStackTraceString());
			}
			else
				getSystemState()->setError(getStackTraceString(getSystemState(),stacktrace,e));
			threadAborting = true;
		}
		if (threadAborting)
		{
			while(!events_queue.empty())
			{
				_R<Event> e=events_queue.front().second;
				EventDispatcher* dispatcher=events_queue.front().first.getPtr();
				if (dispatcher)
					dispatcher->afterHandleEvent(e.getPtr());
				events_queue.pop_front();
			}
			threadAbort();
			started = false;
		}
	}
	delete sbuf;
}
void ASWorker::handleInternalEvent(Event* e)
{
	switch(e->getEventType())
	{
		case BIND_CLASS:
		{
			BindClassEvent* ev=static_cast<BindClassEvent*>(e);
			LOG(LOG_CALLS,"Binding of " << ev->class_name);
			if(ev->tag)
				ev->tag->loadedFrom->buildClassAndBindTag(ev->class_name.raw_buf(),ev->tag);
			else
				ev->base->loadedFrom->buildClassAndInjectBase(ev->class_name.raw_buf(),ev->base);
			LOG(LOG_CALLS,"End of binding of " << ev->class_name);
			break;
		}
		case ROOTCONSTRUCTEDEVENT:
		{
			RootConstructedEvent* ev=static_cast<RootConstructedEvent*>(e);
			LOG(LOG_CALLS,"RootConstructedEvent");
			ev->clip->constructionComplete(ev->_explicit);
			break;
		}
		case FIRST_FRAME_AVAILABLE_EVENT:
		{
			FirstFrameAvailableEvent* ev=static_cast<FirstFrameAvailableEvent*>(e);

			ev->root->setFirstframeavailable();
			if (ev->root == getSystemState()->mainClip)
			{
				getSystemState()->removeJob(getSystemState());
				getSystemState()->addFrameTick(getSystemState());
			}
			else
			{
				if (ev->root->needsActionScript3())
				{
					ev->root->as<MovieClip>()->declareFrame(false);
					ev->root->as<MovieClip>()->initFrame();
				}
				else
				{
					if (ev->root->loaderInfo && ev->root->loaderInfo->getLoader())
						ev->root->loaderInfo->getLoader()->setContent(ev->root);
				}
			}
			break;
		}
		default:
			LOG(LOG_ERROR,"executing internal event in worker, should not happen:"<<e->type);
			break;
	}
}

void ASWorker::jobFence()
{
	state ="terminated";
	rootClip.reset();
	this->incRef(); // ensure this worker is not destroyed to early if we are in shutdown
	this->incRef();
	getVm(getSystemState())->addEvent(_MR(this),_MR(Class<Event>::getInstanceS(getInstanceWorker(),"workerState")),true);
	sem_event_cond.signal();
	this->decRef(); // this worker will be destroyed here if we are in shutdown
}

void ASWorker::threadAbort()
{
	threadAborting=true;
	sem_event_cond.signal();
	if (this->isPrimordial)
		getSystemState()->removeWorker(this);
}

void ASWorker::afterHandleEvent(Event* ev)
{
	if (ev->type=="workerState" && state=="terminated")
	{
		getSystemState()->removeWorker(this);
	}
}
bool ASWorker::addEvent(_NR<EventDispatcher> obj, _R<Event> ev)
{
	if (this->threadAborting)
	{
		if (obj)
			obj->afterHandleEvent(ev.getPtr());
		return false;
	}
	Locker l(event_queue_mutex);
	events_queue.push_back(pair<_NR<EventDispatcher>,_R<Event>>(obj, ev));
	RELEASE_WRITE(ev->queued,true);
	sem_event_cond.signal();
	return true;
}

tiny_string ASWorker::getDefaultXMLNamespace() const
{
	return getSystemState()->getStringFromUniqueId(currentCallContext ? currentCallContext->defaultNamespaceUri : (uint32_t)BUILTIN_STRINGS::EMPTY);
}

uint32_t ASWorker::getDefaultXMLNamespaceID() const
{
	return currentCallContext ? currentCallContext->defaultNamespaceUri : (uint32_t)BUILTIN_STRINGS::EMPTY;
}

void ASWorker::dumpStacktrace()
{
	StackTraceList l;
	fillStackTrace(l);

	tiny_string strace = getStackTraceString(getSystemState(),l,nullptr);
	LOG(LOG_INFO,"current stacktrace:" << strace);
}

void ASWorker::addObjectToGarbageCollector(ASObject* o)
{
	assert(o->getInstanceWorker()==this);
	assert (isVmThread() || o->is<MessageChannel>() || !this->isPrimordial || o->is<ASWorker>() || getSystemState()->isShuttingDown());

	if (o->gcPrev || o->gcNext || this->gcStart == o)
		return;

	assert(o!=this);
	o->markedforgarbagecollection=true;
	o->gccounter.isReachable=false;
	markedAsReachable.erase(o);


	if (!this->gcStart)
	{
		this->gcStart=o;
		this->gcEnd=o;
	}
	else
	{
		if (this->gcEnd)
			this->gcEnd->gcNext=o;
		o->gcPrev=this->gcEnd;
		this->gcEnd=o;
	}
}

void ASWorker::removeObjectFromGarbageCollector(ASObject* o)
{
	assert (isVmThread() || !this->isPrimordial || o->is<ASWorker>() || getSystemState()->isShuttingDown());
	if (o==this)
		return;
	if (o->gcPrev)
		o->gcPrev->gcNext=o->gcNext;
	else
	{
		this->gcStart=o->gcNext;
		if (this->gcStart)
			this->gcStart->gcPrev=nullptr;
	}
	if (o->gcNext)
		o->gcNext->gcPrev=o->gcPrev;
	else
	{
		this->gcEnd=o->gcPrev;
		if (this->gcEnd)
			this->gcEnd->gcNext=nullptr;
	}
	o->gcPrev=nullptr;
	o->gcNext=nullptr;
}

void ASWorker::markObjectAsDeletedInGarbageCollector(ASObject* o)
{
	o->removefromGarbageCollection();
	o->deletedingarbagecollection=true;
	o->destruct();
	o->finalize();
	// flag may be resetted in destruct/finalize
	o->deletedingarbagecollection=true;
	deletedInGClist.push_back(o);
}

void ASWorker::markCheckedObjectsAsReachable(garbagecollectorstate& gcState)
{
	assert(inGC);
	if (getSystemState()->isShuttingDown())
		return;
	for (auto it = gcState.checkedobjects.begin(); it != gcState.checkedobjects.end(); it++)
	{
		if ((*it)->gccounter.ignore
			|| (*it)->deletedingarbagecollection
			|| (*it)->gccounter.hasmember)
			continue;
		LOG_CALL("handleGarbageCollection mark as reached:"<<(*it)->toDebugString());
		(*it)->gccounter.isReachable=true;
		markedAsReachable.insert(*it);
	}
}

void ASWorker::removeGCReachable(ASObject* o)
{
	markedAsReachable.erase(o);
	o->gccounter.isReachable=false;
}

void ASWorker::processGarbageCollection(bool force)
{
	uint64_t currtime = compat_msectiming();
	int64_t diff =  currtime-last_garbagecollection;
	if (!force && !getSystemState()->use_testrunner_date && diff < 10000) // ony execute garbagecollection every 10 seconds
		return;
	last_garbagecollection = currtime;
	if (this->stage)
		this->stage->cleanupDeadHiddenObjects();
	bool hasEntries=this->gcStart;
	// use two loops to make sure objects added during inner loop are handled _after_ the inner loop is complete
	LOG_CALL("start garbage collection");
	inGC=true;
	while (hasEntries)
	{
		ASObject* ogc = this->gcStart;
		hasEntries=false;
		while (ogc)
		{
			ASObject* ogcnext = ogc->gcNext;
			if (ogc->gccounter.isReachable)
			{
				ogc = ogcnext;
				continue;
			}

			assert(!ogc->deletedingarbagecollection);
			this->removeObjectFromGarbageCollector(ogc);
			ogc->markedforgarbagecollection = false;
			if (ogc->handleGarbageCollection())
			{
				assert(ogc->deletedingarbagecollection);
				hasEntries=true;
			}
			if (this->gcStart == this->gcEnd)
				ogc = this->gcStart;
			else
				ogc = ogcnext;
		}
	}
	// delete all objects that were marked for destruction during gc
	while (!deletedInGClist.empty())
	{
		ASObject* ogc = deletedInGClist.front();
		deletedInGClist.pop_front();
		assert(ogc->deletedingarbagecollection);
		assert(!ogc->markedforgarbagecollection);
		markedAsReachable.erase(ogc);
		ogc->gccounter.resetAll();
		ogc->deletedingarbagecollection=false;
		ogc->resetRefCount();
		ogc->resetStoredMemberCount();
		ogc->resetStoredMemberCountStatic();
		ogc->setConstant(false);
		ogc->decRef();
	}
	auto it = markedAsReachable.begin();
	while (it != markedAsReachable.end())
	{
		LOG_CALL("handlegarbagecollection reset reachable:"<<(*it)->toDebugString());
		(*it)->gccounter.resetAll();
		++it;
	}
	markedAsReachable.clear();
	if (force && this->gcStart)
		processGarbageCollection(true);
	inGC=false;
	LOG_CALL("garbage collection done");
}

void ASWorker::registerConstantRef(ASObject* obj)
{
	if (inFinalize || obj->getConstant())
		return;
	constantrefmutex.lock();
	constantrefs.insert(obj);
	constantrefmutex.unlock();
}

asAtom ASWorker::getCurrentGlobalAtom(const asAtom& defaultObj)
{
	// get the current Global object
	asAtom ret = asAtomHandler::invalidAtom;
	call_context* cc = currentCallContext;
	if (!cc)
		ret=defaultObj;
	else if (cc->parent_scope_stack && cc->parent_scope_stack->scope.size() > 0)
		ret = cc->parent_scope_stack->scope[0].object;
	else
	{
		assert_and_throw(cc->curr_scope_stack > 0);
		ret = cc->scope_stack[0];
	}
	return ret;
}

ASFUNCTIONBODY_GETTER(ASWorker, state)
ASFUNCTIONBODY_GETTER(ASWorker, isPrimordial)

ASFUNCTIONBODY_ATOM(ASWorker,_getCurrent)
{
	wrk->incRef();
	ret = asAtomHandler::fromObject(wrk);
}
ASFUNCTIONBODY_ATOM(ASWorker,getSharedProperty)
{
	tiny_string key;
	ARG_CHECK(ARG_UNPACK(key));
	Locker l(wrk->getSystemState()->workerDomain->workersharedobjectmutex);

	multiname m(nullptr);
	m.name_type=multiname::NAME_STRING;
	m.name_s_id=wrk->getSystemState()->getUniqueStringId(key);
	m.ns.push_back(nsNameAndKind(wrk->getSystemState(),"",NAMESPACE));
	m.isAttribute = false;
	if (wrk->getSystemState()->workerDomain->workerSharedObject->hasPropertyByMultiname(m,true,false,wrk))
		wrk->getSystemState()->workerDomain->workerSharedObject->getVariableByMultiname(ret,m,GET_VARIABLE_OPTION::NONE,wrk);
	else
		asAtomHandler::setNull(ret);
}
ASFUNCTIONBODY_ATOM(ASWorker,isSupported)
{
	asAtomHandler::setBool(ret,true);
}
ASFUNCTIONBODY_ATOM(ASWorker,_addEventListener)
{
	ASWorker* th = asAtomHandler::as<ASWorker>(obj);
	EventDispatcher::addEventListener(ret,th,obj,args,argslen);
}
ASFUNCTIONBODY_ATOM(ASWorker,createMessageChannel)
{
	ASWorker* th = asAtomHandler::as<ASWorker>(obj);
	_NR<ASWorker> receiver;
	ARG_CHECK(ARG_UNPACK(receiver));
	if (receiver.isNull())
	{
		createError<ArgumentError>(wrk,kInvalidArgumentError,"receiver");
		return;
	}
	MessageChannel* channel = Class<MessageChannel>::getInstanceSNoArgs(th);
	th->incRef();
	th->addStoredMember();
	channel->sender = th;
	receiver->incRef();
	receiver->addStoredMember();
	channel->receiver = receiver.getPtr();
	wrk->getSystemState()->workerDomain->addMessageChannel(channel);
	ret = asAtomHandler::fromObjectNoPrimitive(channel);
}
ASFUNCTIONBODY_ATOM(ASWorker,_removeEventListener)
{
	EventDispatcher::removeEventListener(ret,wrk,obj,args,argslen);
}
ASFUNCTIONBODY_ATOM(ASWorker,setSharedProperty)
{
	tiny_string key;
	asAtom value=asAtomHandler::invalidAtom;
	ARG_CHECK(ARG_UNPACK(key)(value));
	Locker l(wrk->getSystemState()->workerDomain->workersharedobjectmutex);
	ASATOM_INCREF(value);
	multiname m(nullptr);
	m.name_type=multiname::NAME_STRING;
	m.name_s_id=wrk->getSystemState()->getUniqueStringId(key);
	m.ns.push_back(nsNameAndKind(wrk->getSystemState(),"",NAMESPACE));
	m.isAttribute = false;
	wrk->getSystemState()->workerDomain->workerSharedObject->setVariableByMultiname(m,value,CONST_NOT_ALLOWED,nullptr,wrk);
}
ASFUNCTIONBODY_ATOM(ASWorker,start)
{
	ASWorker* th = asAtomHandler::as<ASWorker>(obj);
	if (th->started)
	{
		createError<ASError>(wrk,kWorkerAlreadyStarted);
		return;
	}
	if (!th->swf.isNull())
	{
		th->started = true;
		wrk->getSystemState()->addJob(th);
	}
	asAtomHandler::setUndefined(ret);
}
ASFUNCTIONBODY_ATOM(ASWorker,terminate)
{
	ASWorker* th = asAtomHandler::as<ASWorker>(obj);
	if (th->isPrimordial)
		asAtomHandler::setBool(ret,false);
	else
	{
		th->threadAborting = true;
		th->parsemutex.lock();
		if (th->parser)
			th->parser->threadAborting = true;
		th->parsemutex.unlock();
		th->threadAbort();
		asAtomHandler::setBool(ret,th->started);
		th->started = false;
		th->getSystemState()->removeWorker(th);
	}
}
