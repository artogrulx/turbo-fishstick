// Sound, made on the fly (no sound files): shots, footsteps, chimes, wind, the storm and the menu music.
#pragma once
#include "util.hpp"

struct Voice {
  int type = 0;  // 0 filtered noise, 1 sine sweep, 2 saw sweep
  double freq = 440, dur = .1, vol = .1, t = 0, phase = 0, delay = 0, pan = 0;
  double x1 = 0, x2 = 0, y1 = 0, y2 = 0, b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

struct Audio {
  static const int RATE = 44100, FRAMES = 735, BUFFERS = 4;
  HWAVEOUT out = nullptr;
  HANDLE event = nullptr;
  std::thread th;
  std::atomic<bool> stop{false};
  std::mutex m;
  std::vector<Voice> voices;
  std::atomic<float> master{.8f}, music{.5f};
  std::atomic<bool> menuMusic{false};
  std::atomic<float> wind{0}, stormHum{0};
  uint32_t seed = 12345;
  double musicT = 0, windLp = 0, windLp2 = 0, stormLp = 0, musicLp = 0, musicLpR = 0;

  float noise() {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(seed & 0xffffff) / 8388608.f - 1.f;
  }
  bool start() {
    event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WAVEFORMATEX f = {};
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 2;
    f.nSamplesPerSec = RATE;
    f.wBitsPerSample = 16;
    f.nBlockAlign = 4;
    f.nAvgBytesPerSec = RATE * 4;
    if (waveOutOpen(&out, WAVE_MAPPER, &f, (DWORD_PTR)event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { out = nullptr; return false; }
    th = std::thread([this] { run(); });
    return true;
  }
  void shutdown() {
    stop = true;
    if (event) SetEvent(event);
    if (th.joinable()) th.join();
    if (out) { waveOutReset(out); waveOutClose(out); out = nullptr; }
  }
  void add(Voice v) {
    if (!out) return;
    if (v.type == 0) {  // low-pass filter for the noise
      double w = 2 * PI * std::min(v.freq, RATE * .45) / RATE, al = std::sin(w) / (2 * .8), c = std::cos(w), a0 = 1 + al;
      v.b0 = (1 - c) / 2 / a0; v.b1 = (1 - c) / a0; v.b2 = v.b0; v.a1 = -2 * c / a0; v.a2 = (1 - al) / a0;
    }
    std::lock_guard<std::mutex> g(m);
    if (voices.size() < 48) voices.push_back(v);
  }
  void burst(double freq, double dur, double vol, double pan = 0, double delay = 0) { Voice v; v.type = 0; v.freq = freq; v.dur = dur; v.vol = vol; v.pan = pan; v.delay = delay; add(v); }
  void thump(double freq, double dur, double vol, double pan = 0, double delay = 0) { Voice v; v.type = 1; v.freq = freq; v.dur = dur; v.vol = vol; v.pan = pan; v.delay = delay; add(v); }
  void tone(double freq, double dur, double delay = 0) { Voice v; v.type = 2; v.freq = freq; v.dur = dur; v.vol = .05; v.delay = delay; add(v); }

  // A slow synth pad for the menu: four chords, soft detuned saws through a moving filter.
  void pad(float &l, float &r) {
    static const double CH[4][4] = {{55.0, 164.81, 220.0, 261.63}, {43.65, 130.81, 174.61, 220.0}, {65.41, 196.0, 246.94, 329.63}, {49.0, 146.83, 196.0, 293.66}};
    double t = musicT, step = 6.0;
    int chord = (int)(t / step) % 4;
    double into = std::fmod(t, step), env = std::min(1.0, into / 1.4) * std::min(1.0, (step - into) / 1.2);
    double sl = 0, sr = 0;
    for (int i = 0; i < 4; i++) {
      double f = CH[chord][i];
      double p1 = std::fmod(t * f * 1.003, 1.0), p2 = std::fmod(t * f * .997, 1.0);
      sl += (p1 * 2 - 1) * (i == 0 ? 1.4 : .6);
      sr += (p2 * 2 - 1) * (i == 0 ? 1.4 : .6);
    }
    double cut = .025 + .02 * (1 + std::sin(t * .37));
    musicLp += (sl * env - musicLp) * cut;
    musicLpR += (sr * env - musicLpR) * cut;
    // a quiet arpeggio on top
    double beat = std::fmod(t * 4, 1.0), note = CH[chord][1 + ((int)(t * 4) % 3)] * 2;
    double arp = std::sin(2 * PI * note * t) * std::exp(-beat * 6) * .16 * env;
    l += (float)((musicLp * .09 + arp * .35) * music);
    r += (float)((musicLpR * .09 + arp * .22) * music);
    musicT += 1.0 / RATE;
  }
  void mix(int16_t *dst) {
    std::lock_guard<std::mutex> g(m);
    float gain = master, windV = wind, stormV = stormHum;
    bool menu = menuMusic;
    for (int i = 0; i < FRAMES; i++) {
      float l = 0, r = 0;
      for (Voice &v : voices) {
        if (v.delay > 0) { v.delay -= 1.0 / RATE; continue; }
        if (v.t >= v.dur) continue;
        double k = v.t / v.dur, amp = v.vol * std::pow(.001 / std::max(.0011, v.vol), k), s;
        if (v.type == 0) {
          double x = noise();
          s = v.b0 * x + v.b1 * v.x1 + v.b2 * v.x2 - v.a1 * v.y1 - v.a2 * v.y2;
          v.x2 = v.x1; v.x1 = x; v.y2 = v.y1; v.y1 = s;
        } else if (v.type == 1) {
          double to = std::max(20.0, v.freq * .3), f = v.freq * std::pow(to / v.freq, k);
          v.phase += f / RATE;
          s = std::sin(v.phase * 2 * PI);
        } else {
          double to = std::max(75.0, v.freq * .4), f = v.freq * std::pow(to / v.freq, k);
          v.phase += f / RATE;
          s = std::fmod(v.phase, 1.0) * 2 - 1;
        }
        l += (float)(s * amp * (1 - std::max(0.0, v.pan)));
        r += (float)(s * amp * (1 + std::min(0.0, v.pan)));
        v.t += 1.0 / RATE;
      }
      if (windV > 0) {
        windLp += (noise() - windLp) * .02;
        windLp2 += (windLp - windLp2) * .03;
        float w = (float)(windLp2 * windV);
        l += w; r += w;
      }
      if (stormV > 0) {
        stormLp += (noise() - stormLp) * .008;
        float w = (float)(stormLp * stormV);
        l += w; r += w;
      }
      if (menu) pad(l, r);
      l *= gain; r *= gain;
      dst[i * 2] = (int16_t)(std::tanh(l) * 32000);
      dst[i * 2 + 1] = (int16_t)(std::tanh(r) * 32000);
    }
    voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice &v) { return v.t >= v.dur; }), voices.end());
  }
  void run() {
    static int16_t data[BUFFERS][FRAMES * 2];
    WAVEHDR hdr[BUFFERS] = {};
    for (int i = 0; i < BUFFERS; i++) {
      hdr[i].lpData = (LPSTR)data[i];
      hdr[i].dwBufferLength = FRAMES * 4;
      waveOutPrepareHeader(out, &hdr[i], sizeof(WAVEHDR));
      mix(data[i]);
      waveOutWrite(out, &hdr[i], sizeof(WAVEHDR));
    }
    while (!stop) {
      WaitForSingleObject(event, 100);
      for (int i = 0; i < BUFFERS; i++)
        if (hdr[i].dwFlags & WHDR_DONE) {
          mix(data[i]);
          waveOutWrite(out, &hdr[i], sizeof(WAVEHDR));
        }
    }
    waveOutReset(out);
    for (int i = 0; i < BUFFERS; i++) waveOutUnprepareHeader(out, &hdr[i], sizeof(WAVEHDR));
  }
};
