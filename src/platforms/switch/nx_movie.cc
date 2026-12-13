#include <switch.h>
#include <SDL.h>
#include <SDL_mixer.h>
#include <GLES2/gl2.h>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
}
#include <string>
#include <vector>
#include <cstdlib>

extern SDL_Window* g_sdl_window;

void PlaySwitchMovieFile(const std::string& filepath) {
  if (filepath.empty()) return;
  AVFormatContext* fmt = nullptr;
  if (avformat_open_input(&fmt, filepath.c_str(), nullptr, nullptr) < 0) return;
  if (avformat_find_stream_info(fmt, nullptr) < 0) { avformat_close_input(&fmt); return; }

  int v_idx = -1, a_idx = -1;
  for (unsigned i = 0; i < fmt->nb_streams; ++i) {
    if (fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && v_idx < 0) v_idx = i;
    if (fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && a_idx < 0) a_idx = i;
  }
  if (v_idx < 0) { avformat_close_input(&fmt); return; }

  const AVCodec* v_dec = avcodec_find_decoder(fmt->streams[v_idx]->codecpar->codec_id);
  if (!v_dec) { avformat_close_input(&fmt); return; }
  AVCodecContext* v_ctx = avcodec_alloc_context3(v_dec);
  if (!v_ctx) { avformat_close_input(&fmt); return; }
  if (avcodec_parameters_to_context(v_ctx, fmt->streams[v_idx]->codecpar) < 0) { avcodec_free_context(&v_ctx); avformat_close_input(&fmt); return; }
  if (avcodec_open2(v_ctx, v_dec, nullptr) < 0) { avcodec_free_context(&v_ctx); avformat_close_input(&fmt); return; }

  AVCodecContext* a_ctx = nullptr;
  SwrContext* swr = nullptr;
  std::vector<uint8_t> pcm_buf;
  if (a_idx >= 0) {
    const AVCodec* a_dec = avcodec_find_decoder(fmt->streams[a_idx]->codecpar->codec_id);
    if (a_dec) {
      a_ctx = avcodec_alloc_context3(a_dec);
      if (!a_ctx) { a_ctx = nullptr; }
      else if (avcodec_parameters_to_context(a_ctx, fmt->streams[a_idx]->codecpar) < 0) { avcodec_free_context(&a_ctx); }
      else if (avcodec_open2(a_ctx, a_dec, nullptr) >= 0) {
        AVChannelLayout out_ch = AV_CHANNEL_LAYOUT_STEREO;
        swr_alloc_set_opts2(&swr, &out_ch, AV_SAMPLE_FMT_S16, 44100, &a_ctx->ch_layout, a_ctx->sample_fmt, a_ctx->sample_rate, 0, nullptr);
        if (swr) swr_init(swr);
      }
    }
  }
  int w = v_ctx->width, h = v_ctx->height;
  SwsContext* sws = (w > 0 && h > 0) ? sws_getContext(w, h, v_ctx->pix_fmt, w, h, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr) : nullptr;
  AVFrame* frm = av_frame_alloc();
  AVFrame* rgb = sws ? av_frame_alloc() : nullptr;
  if (!sws || !frm || !rgb) {
    if (rgb) av_frame_free(&rgb);
    if (frm) av_frame_free(&frm);
    if (sws) sws_freeContext(sws);
    if (swr) swr_free(&swr);
    if (a_ctx) avcodec_free_context(&a_ctx);
    avcodec_free_context(&v_ctx); avformat_close_input(&fmt);
    return;
  }
  std::vector<uint8_t> img_buf((size_t)w * h * 4);
  if (img_buf.empty() || av_image_fill_arrays(rgb->data, rgb->linesize, img_buf.data(), AV_PIX_FMT_RGBA, w, h, 1) < 0) {
    av_frame_free(&rgb); av_frame_free(&frm); sws_freeContext(sws);
    if (swr) swr_free(&swr); if (a_ctx) avcodec_free_context(&a_ctx);
    avcodec_free_context(&v_ctx); avformat_close_input(&fmt);
    return;
  }

  AVPacket* pkt = av_packet_alloc();
  if (!pkt) {
    av_frame_free(&rgb); av_frame_free(&frm); sws_freeContext(sws);
    if (swr) swr_free(&swr); if (a_ctx) avcodec_free_context(&a_ctx);
    avcodec_free_context(&v_ctx); avformat_close_input(&fmt);
    return;
  }
  if (a_ctx && swr) {
    while (appletMainLoop() && av_read_frame(fmt, pkt) >= 0) {
      if (pkt->stream_index == a_idx && avcodec_send_packet(a_ctx, pkt) == 0) {
        while (avcodec_receive_frame(a_ctx, frm) == 0) {
          int out_samples = av_rescale_rnd(swr_get_delay(swr, a_ctx->sample_rate) + frm->nb_samples, 44100, a_ctx->sample_rate, AV_ROUND_UP);
          size_t old_sz = pcm_buf.size();
          pcm_buf.resize(old_sz + out_samples * 4);
          uint8_t* out_ptr[1] = {pcm_buf.data() + old_sz};
          int conv = swr_convert(swr, out_ptr, out_samples, (const uint8_t**)frm->data, frm->nb_samples);
          pcm_buf.resize(old_sz + (conv > 0 ? conv * 4 : 0));
        }
      }
      av_packet_unref(pkt);
    }
    av_seek_frame(fmt, v_idx, 0, AVSEEK_FLAG_BACKWARD);
    avcodec_flush_buffers(v_ctx);
  }

  Mix_Chunk* vchunk = nullptr;
  if (!pcm_buf.empty()) {
    vchunk = Mix_QuickLoad_RAW(pcm_buf.data(), (Uint32)pcm_buf.size());
    if (vchunk) { Mix_Volume(14, 128); Mix_PlayChannel(14, vchunk, 0); }
  }

  GLuint tex = 0; glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  const char* vs_s = "attribute vec2 aP;attribute vec2 aT;varying vec2 vT;void main(){vT=aT;gl_Position=vec4(aP,0.0,1.0);}";
  const char* fs_s = "precision mediump float;uniform sampler2D uS;varying vec2 vT;void main(){gl_FragColor=texture2D(uS,vT);}";
  GLuint vs = glCreateShader(GL_VERTEX_SHADER); glShaderSource(vs, 1, &vs_s, 0); glCompileShader(vs);
  GLuint fs = glCreateShader(GL_FRAGMENT_SHADER); glShaderSource(fs, 1, &fs_s, 0); glCompileShader(fs);
  GLuint prg = glCreateProgram(); glAttachShader(prg, vs); glAttachShader(prg, fs);
  glBindAttribLocation(prg, 0, "aP"); glBindAttribLocation(prg, 1, "aT"); glLinkProgram(prg);

  double fps = av_q2d(fmt->streams[v_idx]->avg_frame_rate);
  if (fps <= 1.0 || fps > 120.0) fps = 24.0;
  Uint32 frame_ms = (Uint32)(1000.0 / fps);

  PadState pad; padConfigureInput(1, HidNpadStyleSet_NpadStandard); padInitializeDefault(&pad);
  bool skip = false;
  while (!skip && appletMainLoop() && av_read_frame(fmt, pkt) >= 0) {
    if (pkt->stream_index == v_idx && avcodec_send_packet(v_ctx, pkt) == 0) {
      while (!skip && avcodec_receive_frame(v_ctx, frm) == 0) {
        Uint32 t0 = SDL_GetTicks();
        sws_scale(sws, frm->data, frm->linesize, 0, h, rgb->data, rgb->linesize);
        bool wide = (getenv("RLVM_WIDE") && getenv("RLVM_WIDE")[0] == '1');
        int vw = wide ? 1280 : (int)(720.0f * ((float)w / (float)h));
        if (vw > 1280) vw = 1280;
        glViewport(0, 0, 1280, 720); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        glViewport((1280 - vw) / 2, 0, vw, 720);
        glUseProgram(prg); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img_buf.data());
        const float q[] = {-1,-1,0,1, 1,-1,1,1, 1,1,1,0, -1,1,0,0};
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, q);

glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, q + 2);
        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
        SDL_GL_SwapBuffers();
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & (HidNpadButton_A | HidNpadButton_B | HidNpadButton_X | HidNpadButton_Plus)) skip = true;
        HidTouchScreenState ts = {0};
        if (hidGetTouchScreenStates(&ts, 1) && ts.count > 0) skip = true;
        Uint32 dt = SDL_GetTicks() - t0;
        if (dt < frame_ms) SDL_Delay(frame_ms - dt);
      }
    }
    av_packet_unref(pkt);
  }

  if (vchunk) { Mix_HaltChannel(14); Mix_FreeChunk(vchunk); }
  glDeleteTextures(1, &tex); glDeleteProgram(prg); glDeleteShader(vs); glDeleteShader(fs);
  av_packet_free(&pkt); av_frame_free(&rgb); av_frame_free(&frm); sws_freeContext(sws);
  if (swr) swr_free(&swr); if (a_ctx) avcodec_free_context(&a_ctx);
  avcodec_free_context(&v_ctx); avformat_close_input(&fmt);
}
