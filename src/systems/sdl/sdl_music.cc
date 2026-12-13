// -*- Mode: C++; tab-width:2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
// vi:tw=80:et:ts=2:sts=2
//
// -----------------------------------------------------------------------
//
// This file is part of RLVM, a RealLive virtual machine clone.
//
// -----------------------------------------------------------------------
//
// Copyright (C) 2008 Elliot Glaysher
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
//
// -----------------------------------------------------------------------

#include "systems/sdl/sdl_music.h"

#include <SDL_mixer.h>
#include <boost/algorithm/string.hpp>
#include <boost/filesystem/operations.hpp>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "systems/base/system.h"
#include "systems/sdl/sdl_audio_locker.h"
#include "utilities/exception.h"

namespace fs = boost::filesystem;

const int STOP_AT_END = -1;
const int STOP_NOW = -2;

const int DEFAULT_FADE_MS = 10;

std::shared_ptr<SDLMusic> SDLMusic::s_currently_playing;
// Destroyed on the main thread (under SDLAudioLocker) by the next FadeIn or
// destructor call; never reset from the SDL_mixer audio callback, where the
// destructor would try to take SDLAudioLocker inside the locked callback.
std::shared_ptr<SDLMusic> SDLMusic::s_pending_destroy;
bool SDLMusic::s_bgm_enabled = true;
int SDLMusic::s_computed_bgm_vol = 128;
static const int kNwaChannel = 16;

void SDLMusic::SetComputedBgmVolume(const int in) {
  s_computed_bgm_vol = in / 2;
  SDLAudioLocker locker;
  if (s_currently_playing && s_currently_playing->nwa_chunk_ &&
      s_currently_playing->nwa_playing_)
    Mix_Volume(kNwaChannel, s_computed_bgm_vol);
}

// -----------------------------------------------------------------------
// SDLMusic
// -----------------------------------------------------------------------

SDLMusic::SDLMusic(const SoundSystem::DSTrack& track, WAVFILE* wav,
                   Mix_Chunk* nwa_chunk)
    : file_(wav),
      nwa_chunk_(nwa_chunk),
      track_(track),
      fadetime_total_(0),
      fade_in_ms_(0),
      music_paused_(false) {
  // Advance the audio stream to the starting point
  if (wav && track.from > 0)
    wav->Seek(track.from);
}

SDLMusic::~SDLMusic() {
  SDLAudioLocker locker;
  delete file_;
  if (nwa_chunk_) {
    Mix_HaltChannel(kNwaChannel);
    Mix_FreeChunk(nwa_chunk_);
    nwa_chunk_ = nullptr;
    nwa_playing_ = false;
  }

  if (s_currently_playing.get() == this)
    s_currently_playing.reset();
  // Main-thread destructor: safe point to also drain a track retired by the
  // audio callback (its destructor may run here under our lock).
  s_pending_destroy.reset();
}

bool SDLMusic::IsLooping() const {
  SDLAudioLocker locker;
  return loop_point_ != STOP_AT_END;
}

bool SDLMusic::IsFading() const {
  SDLAudioLocker locker;
  return fadetime_total_ > 0;
}

void SDLMusic::Play(bool loop) { FadeIn(loop, DEFAULT_FADE_MS); }

void SDLMusic::Stop() {
  SDLAudioLocker locker;
  if (nwa_chunk_ && nwa_playing_) {
    Mix_HaltChannel(kNwaChannel);
    nwa_playing_ = false;
  }
  if (s_currently_playing.get() == this)
    s_currently_playing.reset();
}

void SDLMusic::FadeIn(bool loop, int fade_in_ms) {
  SDLAudioLocker locker;

  // Drain a track retired by the audio callback (destruction here is safe:
  // main thread, audio lock held, no re-entrant self-destruction).
  s_pending_destroy.reset();

  if (loop)
    loop_point_ = track_.loop;
  else
    loop_point_ = STOP_AT_END;

  fade_count_ = 0;
  fade_in_ms_ = fade_in_ms;
  s_currently_playing = shared_from_this();

  if (nwa_chunk_) {
    Mix_HaltChannel(kNwaChannel);
    Mix_Volume(kNwaChannel, s_computed_bgm_vol);
    nwa_playing_ =
        Mix_PlayChannel(kNwaChannel, nwa_chunk_, loop ? -1 : 0) >= 0;
  }
}

void SDLMusic::FadeOut(int fade_out_ms) {
  SDLAudioLocker locker;
  fade_count_ = 0;
  if (!file_) {
    if (nwa_chunk_ && nwa_playing_) {
      Mix_HaltChannel(kNwaChannel);
      nwa_playing_ = false;
    }
    if (s_currently_playing.get() == this)
      s_currently_playing.reset();
    return;
  }
  if (fade_out_ms <= 0)
    fade_out_ms = DEFAULT_FADE_MS;
  fadetime_total_ = fade_out_ms;
}

void SDLMusic::Pause() {
  SDLAudioLocker locker;
  music_paused_ = true;
  if (nwa_chunk_ && nwa_playing_) Mix_Pause(kNwaChannel);
}

void SDLMusic::Unpause() {
  SDLAudioLocker locker;
  music_paused_ = false;
  if (nwa_chunk_ && nwa_playing_) Mix_Resume(kNwaChannel);
}

std::string SDLMusic::GetName() const {
  SDLAudioLocker locker;
  return track_.name;
}

int SDLMusic::BgmStatus() const {
  SDLAudioLocker locker;

  if (music_paused_)
    return 0;
  else if (IsFading())
    return 2;
  else
    return 1;
}

// static
void SDLMusic::MixMusic(void* udata, Uint8* stream, int len) {
  // Inside an SDL_LockAudio() section set up by SDL_Mixer! Don't lock here!
  // Hold a local shared_ptr while mixing: the main thread's Stop/FadeOut is
  // serialized by the audio lock, and if destruction is deferred to the
  // callback, this copy is the last reference, so the destructor would run
  // here. Defer such destruction to the main thread instead of deleting the
  // object (and calling SDLAudioLocker) inside the locked audio callback.
  std::shared_ptr<SDLMusic> self = s_currently_playing;
  SDLMusic* music = self.get();

  int count;
  if (!music || !music->file_ || music->music_paused_) {
    memset(stream, 0, len);
    return;
  }
  if (!s_bgm_enabled) {
    // BGM disabled: silence, and retire the track immediately. Without this
    // a fading-out track never completes (bgmWait/bgmFadeOutEx poll
    // BgmStatus()==0 and would hang the script), and a plain playing track
    // would keep BgmStatus()==1 until it happened to reach EOF. Clearing
    // both fades first makes IsFading() false either way.
    music->fadetime_total_ = 0;
    music->fade_in_ms_ = 0;
    music->loop_point_ = STOP_NOW;
    if (s_currently_playing.get() == music) {
      // Move it to a deferred-destruction slot instead of reset()-ing:
      // reset() here could run ~SDLMusic (which takes SDLAudioLocker) in
      // this already-locked callback.
      s_pending_destroy = std::move(s_currently_playing);
    }
    memset(stream, 0, len);
    return;
  }
  count = music->file_->Read((char*)stream, 4, len / 4);

  if (count != len / 4) {
    memset(stream + count * 4, 0, len - count * 4);
    if (music->loop_point_ == STOP_AT_END) {
      music->loop_point_ = STOP_NOW;
      if (s_currently_playing.get() == music)
        s_pending_destroy = std::move(s_currently_playing);
    } else {
      music->file_->Seek(music->loop_point_);
      music->file_->Read((char*)(stream + count * 4), 4, len / 4 - count);
    }
  }

  int cur_vol = s_computed_bgm_vol;
  // Compute in fadetime results.
  if (music->fade_in_ms_) {
    int count_total = music->fade_in_ms_ * (WAVFILE::freq / 1000);
    if (music->fade_count_ > count_total) {
      music->fade_in_ms_ = 0;
    } else {
      cur_vol = cur_vol * (music->fade_count_) / count_total;
      music->fade_count_ += len / 4;
    }
  } else if (music->fadetime_total_) {
    int count_total = music->fadetime_total_ * (WAVFILE::freq / 1000);
    if (music->fade_count_ > count_total) {
      music->loop_point_ = STOP_NOW;
      if (s_currently_playing.get() == music)
        s_pending_destroy = std::move(s_currently_playing);
      memset(stream, 0, len);
      return;
    }

    cur_vol = cur_vol * (count_total - music->fade_count_) / count_total;
    music->fade_count_ += len / 4;
  }

  if (cur_vol != SDL_MIX_MAXVOLUME) {
    char stream_dup[len];  // NOLINT
    memcpy(stream_dup, stream, len);
    memset(stream, 0, len);
    SDL_MixAudio(stream, (Uint8*)stream_dup, len, cur_vol);
  }
}

template <typename TYPE>
WAVFILE* BuildMusicImplementation(FILE* file, int size) {
  return WAVFILE::MakeConverter(new TYPE(file, size));
}

std::shared_ptr<SDLMusic> SDLMusic::CreateMusic(
    System& system,
    const SoundSystem::DSTrack& track) {
  typedef std::vector<
    std::pair<std::string, std::function<WAVFILE*(FILE*, int)>>> FileTypes;
  static FileTypes types = {{"wav", &BuildMusicImplementation<WAVFILE_Stream>},
                            {"nwa", &BuildMusicImplementation<NWAFILE>},
                            {"ogg", &BuildMusicImplementation<OggFILE>}};

  fs::path file_path = system.FindFile(track.file, SOUND_FILETYPES);
  if (file_path.empty()) {
    std::ostringstream oss;
    oss << "Could not find music file \"" << track.file << "\".";
    throw rlvm::Exception(oss.str());
  }

  const std::string& raw_path = file_path.native();
  for (FileTypes::const_iterator it = types.begin(); it != types.end(); ++it) {
    if (boost::iends_with(raw_path, it->first)) {
      FILE* f = fopen(raw_path.c_str(), "rb"); if (f) setvbuf(f, nullptr, _IOFBF, 524288);
      if (f == 0) {
        std::ostringstream oss;
        oss << "Could not open \"" << file_path << "\" for reading.";
        throw std::runtime_error(oss.str());
      }
      if (it->first == "nwa") {
        int sz = 0; char* buf = NWAFILE::ReadAll(f, sz); fclose(f);
        if (buf && sz > 0) {
          Mix_Chunk* chunk = Mix_LoadWAV_RW(SDL_RWFromMem(buf, sz), 1);
          delete[] buf;
          if (chunk) {
            return std::shared_ptr<SDLMusic>(
                new SDLMusic(track, nullptr, chunk));
          }
        }
        continue;
      }
      fseek(f, 0, SEEK_END); int size = ftell(f); rewind(f);
      WAVFILE* w = it->second(f, size);
      if (w) return std::shared_ptr<SDLMusic>(new SDLMusic(track, w));
    }
  }
  throw std::runtime_error("Unsupported music file: " + file_path.string());
}
