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

#ifndef SWF_MOVIE_H
#define SWF_MOVIE_H 1

#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include "backends/security.h"
#include "backends/urlutils.h"
#include "caseless_string.h"
#include "parsing/tags.h"
#include "swftypes.h"
#include "tiny_string.h"
#include "utils/optional.h"
#include "utils/span.h"

namespace lightspark
{

class SystemState;
class DisplayObject;

// Based on Ruffle's `ruffle_common::tag_utils::SwfMovie`.
class SWFMovie
{
	using FlashVarPair = std::pair<tiny_string, tiny_string>;
	using SandboxType = SecurityManager::SANDBOXTYPE;
	using DictionaryTagRef = std::reference_wrapper<DictionaryTag>;
	using FontTagRef = std::reference_wrapper<FontTag>;
private:
	SystemState* sys;
	Mutex dictMutex;
	std::unordered_map<uint32_t, DictionaryTagRef> dictTags;
	std::unordered_map
	<
		tiny_string,
		FontTagRef,
		CaselessHash
	> embeddedFonts;
	std::map<uint32_t, FontTagRef> embeddedFontsByID;
	SWFExtHeader header;

	std::vector<uint8_t> data;
	URLInfo url;
	Optional<URLInfo> loaderURL;
	std::vector<FlashVarPair> flashVars;
	TextEncoding encoding;
	size_t compressedSize;
	size_t bytesLoaded;
	bool _isMovie;
	SandboxType sandboxType;

	static SandboxType inferSandboxType
	(
		const URLInfo& url,
		const SWFExtHeader& header
	);

	void addFlashVarsFromURL();
public:
	SWFMovie
	(
		SystemState* _sys,
		uint8_t swfVersion,
		Optional<const URLInfo&> _loaderURL = {}
	);

	SWFMovie
	(
		SystemState* _sys,
		uint8_t swfVersion,
		size_t _compresedSize,
		Optional<const URLInfo&> _loaderURL = {}
	);

	SWFMovie
	(
		SystemState* _sys,
		uint8_t swfVersion,
		Span<const uint8_t> compressedData,
		Optional<const URLInfo&> _loaderURL = {}
	);

	SWFMovie(SystemState* _sys, const URLInfo& _url);

	SWFMovie
	(
		SystemState* _sys,
		Span<const uint8_t> _data,
		const URLInfo& _url,
		Optional<const URLInfo&> _loaderURL = {}
	);

	SWFMovie(SystemState* _sys, const URLInfo& _url, size_t size);
	SystemState* getSys() const { return sys; }
	const SWFHeader& getHeader() const { return header; }
	uint8_t getVersion() const { return header.version; }
	Span<const uint8_t> getData() const { return makeSpan(data); }
	const TextEncoding& getEncoding() const { return encoding; }
	Twips getWidth() const { return getStageSize().x; }
	Twips getHeight() const { return getStageSize().y; }
	const URLInfo& getURL() const { return url; }
	void setURL(const URLInfo& _url) { url = _url; }
	Optional<const URLInfo&> getLoaderURL() const
	{
		return loaderURL.asRef();
	}

	Span<const FlashVarPair> getFlashVars() const
	{
		return makeSpan(flashVars);
	}

	template<typename Iter>
	void addFlashVars(Iter begin, Iter end)
	{
		flashVars.insert(flashVars.end(), begin, end);
	}

	void addFlashVars(Span<const FlashVarPair> vars)
	{
		addFlashVars(vars.begin(), vars.end());
	}

	size_t getCompressedSize() const { return compressedSize; }
	size_t getBytesLoaded() const { return bytesLoaded; }
	size_t getSize() const { return header.size; }
	bool isAS3() const { return header.isAS3(); }
	const Rect<Twips>& getFrameSize() const
	{
		return header.frameSize;
	}

	Vector2Twips getStageSize() const
	{
		return getFrameSize().size();
	}

	uint16_t getTotalFrames() const { return header.frameCount; }
	const FIXED8& getFrameRate() const { return header.frameRate; }
	bool isMovie() const { return _isMovie; }
	const SandboxType& getSandboxType() const { return sandboxType; }

	void addToDictionary(DictionaryTag& tag);
	DictionaryTag* dictionaryLookup(uint32_t id);
	DictionaryTag* dictionaryLookupByName(const tiny_string& name);
	void registerEmbeddedFont(const tiny_string& name, FontTag& tag);
	FontTag* getEmbeddedFont(const tiny_string& name) const;
	FontTag* getEmbeddedFontByID(uint32_t id) const;
	DisplayObject* createInstanceById(uint32_t id);
	DisplayObject* createClipByExportName(const tiny_string& name);
};

class EmptyTag {};

// Based on Ruffle's `ruffle_common::tag_utils::SwfSlice`.
class SWFSpan
{
private:
	SWFMovie& movie;
	size_t start;
	size_t end;
public:
	SWFSpan(SWFMovie& _movie, EmptyTag) : SWFSpan(_movie, 0, 0) {}
	SWFSpan(SWFMovie& _movie) : SWFSpan
	(
		_movie,
		0,
		_movie.getData().getSize()
	) {}

	SWFSpan
	(
		SWFMovie& _movie,
		size_t _start,
		size_t _end
	) : movie(_movie), start(_start), end(_end) {}

	SWFSpan toSubSpan(Span<const uint8_t> span) const;
	SWFSpan toUnboundedSubSpan(Span<const uint8_t> span) const;
	SWFSpan subSpan(size_t _start, size_t _end) const;

	Span<const uint8_t> getData() const
	{
		return movie.getData().trySubSpan(start, getSize());
	}

	uint8_t getVersion() const { return movie.getVersion(); }
	bool isEmpty() const { return end == start; }
	bool empty() const { return isEmpty(); }
	size_t getSize() const { return end - start; }
};

}
#endif /* SWF_MOVIE_H */
