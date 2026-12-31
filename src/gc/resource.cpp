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

#include "gc/context.h"
#include "gc/resource.h"
#include "logger.h"

using namespace lightspark;

// Loosely based on Gnash's `GcResource`.

GcResource::GcResource(GcContext& ctx) : reachable(false)
{
	ctx.addResource(this);
}

void GcResource::setReachable()
{
	// TODO: Add a `LOG_DEBUG` log level for debugging purposes.
	if (reachable)
	{
		LOG
		(
			LOG_TRACE,
			"GcResource::setReachable: "
			"Instance " << this << " is already reachable, "
			"returning early."
		);
		return;
	}

	LOG
	(
		LOG_TRACE,
		"GcResource::setReachable: "
		"Instance " << this << " is set to reachable, "
		"scaning for reachable resources inside it."
	);
	reachable = true;
	markReachableResources();

}

void GcResource::markReachableResources()
{
	assert(reachable);

	// TODO: Add a `LOG_DEBUG` log level for debugging purposes.
	LOG
	(
		LOG_TRACE,
		"GcResource::markReachableResources: "
		"Derived class didn't override this method."
	);
}

void* GcResource::operator new(size_t size, GcContext& ctx)
{
	(void)ctx;
	return ::operator new(size);
}

void GcResource::operator delete(void* ptr)
{
	::operator delete(ptr);
}

void GcResource::operator delete(void* ptr, size_t size)
{
	::operator delete(ptr, size);
}
