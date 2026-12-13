#include "systems/sdl/sdl_sound_chunk.h"
#include <SDL_mixer.h>
#include <vorbis/vorbisfile.h>
#include <boost/algorithm/string.hpp>
#include <cstdio>
#include <vector>
#include <cstring>
#include "systems/base/sound_system.h"
#include "systems/sdl/sdl_audio_locker.h"
#include "xclannad/wavfile.h"

SDLSoundChunk::PlayingTable SDLSoundChunk::s_playing_table;

namespace {
Mix_Chunk* LoadOggDirect(const char* filepath, void** out_abuf) {
  OggVorbis_File vf;
  if (ov_fopen(filepath, &vf) < 0) return nullptr;
  vorbis_info* vi = ov_info(&vf, -1);
  if (!vi) { ov_clear(&vf); return nullptr; }

  std::vector<char> pcm;
  char buf[4096];
  int section = 0;
  long ret = 0;
  while ((ret = ov_read(&vf, buf, sizeof(buf), 0, 2, 1, &section)) > 0) {
    pcm.insert(pcm.end(), buf, buf + ret);
  }
  ov_clear(&vf);
  if (pcm.empty()) return nullptr;

  Uint8* abuf = (Uint8*)SDL_malloc(pcm.size());
  std::memcpy(abuf, pcm.data(), pcm.size());
  *out_abuf = abuf;
  return Mix_QuickLoad_RAW(abuf, (Uint32)pcm.size());
}
}  // namespace

SDLSoundChunk::SDLSoundChunk(const boost::filesystem::path& path)
    : abuf_(nullptr), sample_(LoadSample(path, &abuf_)) {}

SDLSoundChunk::SDLSoundChunk(char* data, int length)
    : sample_(Mix_LoadWAV_RW(SDL_RWFromMem(data, length + 0x2c), 1)),
      data_(data),
      abuf_(nullptr) {}

SDLSoundChunk::~SDLSoundChunk() {
  if (sample_) Mix_FreeChunk(sample_);
  if (abuf_) SDL_free(abuf_);
  data_.reset();
}

Mix_Chunk* SDLSoundChunk::LoadSample(const boost::filesystem::path& path, void** abuf) {
  *abuf = nullptr;
  if (boost::iequals(path.extension().string(), ".nwa")) {
    FILE* f = fopen(path.native().c_str(), "rb"); if (f) setvbuf(f, nullptr, _IOFBF, 524288);
    if (!f) return NULL;
    int size = 0;
    char* data = NWAFILE::ReadAll(f, size);
    fclose(f);
    Mix_Chunk* chunk = Mix_LoadWAV_RW(SDL_RWFromMem(data, size), 1);
    delete[] data;
    return chunk;
  } else if (boost::iequals(path.extension().string(), ".ogg")) {
    return LoadOggDirect(path.native().c_str(), abuf);
  } else {
    return Mix_LoadWAV(path.native().c_str());
  }
}

void SDLSoundChunk::PlayChunkOn(int channel, int loops) {
  if (!sample_) return;
  {
    SDLAudioLocker locker;
    s_playing_table[channel] = shared_from_this();
  }
  Mix_PlayChannel(channel, sample_, loops);
}

void SDLSoundChunk::FadeInChunkOn(int channel, int loops, int ms) {
  if (!sample_) return;
  {
    SDLAudioLocker locker;
    s_playing_table[channel] = shared_from_this();
  }
  Mix_FadeInChannel(channel, sample_, loops, ms);
}

void SDLSoundChunk::SoundChunkFinishedPlayback(int channel) {
  // Called from the SDL_mixer audio callback (or with the audio lock held by
  // Mix_HaltChannel etc.); SDL docs forbid calling SDL_LockAudio() here. The
  // main thread updates s_playing_table under SDLAudioLocker, which excludes
  // this callback while it runs, so the map access below is serialized
  // WITHOUT taking the lock. Keep the entry alive via a local copy and let
  // it drop at scope exit; the Mixer no longer plays this chunk, so the
  // Mix_FreeChunk in ~SDLSoundChunk cannot race playback.
  PlayingTable::iterator it = s_playing_table.find(channel);
  if (it == s_playing_table.end()) return;
  std::shared_ptr<SDLSoundChunk> finished = it->second;
  // If the channel was already reused by the main thread, Mix_GetChunk
  // points at the new owner's chunk: the table entry is no longer ours and
  // a stale finished-callback must not erase or destroy it.
  if (finished && finished->sample_ && Mix_GetChunk(channel) != finished->sample_)
    return;
  s_playing_table.erase(it);
}

void SDLSoundChunk::StopChannel(int channel) {
  Mix_HaltChannel(channel);
}

void SDLSoundChunk::StopAllChannels() {
  Mix_HaltChannel(-1);
}

void SDLSoundChunk::FadeOut(int channel, int ms) {
  Mix_FadeOutChannel(channel, ms);
}

int SDLSoundChunk::FindNextFreeExtraChannel() {
  for (int i = 8; i < 64; ++i) {
    if (!Mix_Playing(i)) return i;
  }
  return -1;
}
