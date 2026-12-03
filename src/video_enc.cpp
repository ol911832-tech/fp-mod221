// v0.55.0: codificador del modo video (ver video_enc.hpp).
#include <Geode/Geode.hpp>
#include <Geode/fmod/fmod.hpp>
#include "video_enc.hpp"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

using namespace geode::prelude;

namespace fpvid {
namespace {

template <class T> void rel(T*& p) { if (p) { p->Release(); p = nullptr; } }

struct State {
	IMFSinkWriter* w = nullptr;
	DWORD vs = 0, as = 0;
	bool on = false, audio = false, nv12 = false, mf = false, com = false;
	int W = 0, H = 0, fps = 60, n = 0;
	// audio ya decodificado (PCM 16 bits intercalado)
	std::vector<int16_t> pcm;
	int sr = 48000, ch = 2;
	int64_t written = 0;      // muestras (por canal) escritas
	int64_t silence = 0;      // muestras de silencio antes del nivel
	int64_t songFrom = 0;     // primera muestra de la cancion
	float musicGain = 1.f;    // v0.56.1
	// v0.56.1: sonidos sueltos (campanas) mezclados encima de la cancion
	struct Snd { const std::vector<int16_t>* pcm; int64_t at; float gain; };
	std::vector<Snd> snds;
	std::map<std::string, std::vector<int16_t>> cache; // ya decodificados, al ritmo y canales del video
	std::string err;
} S;

std::string hr(const char* what, HRESULT h) { return fmt::format("{} (0x{:08X})", what, static_cast<uint32_t>(h)); }

// ------------------------------------------------------------------ audio: la cancion con el FMOD del juego
bool decodeSong(const std::string& path, std::vector<int16_t>& out, int& rate, int& chans, std::string& why) {
	auto engine = FMODAudioEngine::sharedEngine();
	if (!engine || !engine->m_system) { why = "sin FMOD"; return false; }
	FMOD::Sound* snd = nullptr;
	FMOD_RESULT r = engine->m_system->createSound(path.c_str(), FMOD_OPENONLY | FMOD_ACCURATETIME, nullptr, &snd);
	if (r != FMOD_OK || !snd) { why = fmt::format("FMOD no abre la cancion ({})", static_cast<int>(r)); return false; }
	FMOD_SOUND_TYPE type; FMOD_SOUND_FORMAT format; int ch = 0, bits = 0;
	float freq = 44100.f;
	snd->getFormat(&type, &format, &ch, &bits);
	snd->getDefaults(&freq, nullptr);
	std::vector<uint8_t> raw;
	raw.reserve(1 << 24);
	std::vector<uint8_t> chunk(1 << 20);
	for (;;) {
		unsigned int got = 0;
		r = snd->readData(chunk.data(), static_cast<unsigned int>(chunk.size()), &got);
		if (got > 0) raw.insert(raw.end(), chunk.begin(), chunk.begin() + got);
		if (r != FMOD_OK || got == 0) break;
	}
	snd->release();
	if (ch <= 0 || raw.empty()) { why = "cancion vacia"; return false; }
	// a int16
	std::vector<int16_t> s16;
	if (format == FMOD_SOUND_FORMAT_PCM16) {
		s16.resize(raw.size() / 2);
		std::memcpy(s16.data(), raw.data(), s16.size() * 2);
	} else if (format == FMOD_SOUND_FORMAT_PCMFLOAT) {
		const size_t k = raw.size() / 4; s16.resize(k);
		const float* f = reinterpret_cast<const float*>(raw.data());
		for (size_t i = 0; i < k; i++) s16[i] = static_cast<int16_t>(std::clamp(f[i], -1.f, 1.f) * 32767.f);
	} else if (format == FMOD_SOUND_FORMAT_PCM8) {
		s16.resize(raw.size());
		for (size_t i = 0; i < raw.size(); i++) s16[i] = static_cast<int16_t>((static_cast<int>(raw[i]) - 128) << 8);
	} else if (format == FMOD_SOUND_FORMAT_PCM24) {
		const size_t k = raw.size() / 3; s16.resize(k);
		for (size_t i = 0; i < k; i++) s16[i] = static_cast<int16_t>((raw[i * 3 + 1]) | (static_cast<int8_t>(raw[i * 3 + 2]) << 8));
	} else if (format == FMOD_SOUND_FORMAT_PCM32) {
		const size_t k = raw.size() / 4; s16.resize(k);
		const int32_t* p = reinterpret_cast<const int32_t*>(raw.data());
		for (size_t i = 0; i < k; i++) s16[i] = static_cast<int16_t>(p[i] >> 16);
	} else { why = fmt::format("formato de audio {} no soportado", static_cast<int>(format)); return false; }
	// a 1 o 2 canales
	const int outCh = ch >= 2 ? 2 : 1;
	const size_t frames = s16.size() / ch;
	std::vector<int16_t> mix(frames * outCh);
	for (size_t i = 0; i < frames; i++) {
		if (outCh == 1) mix[i] = s16[i * ch];
		else { mix[i * 2] = s16[i * ch]; mix[i * 2 + 1] = s16[i * ch + 1]; }
	}
	// AAC solo acepta 44100 o 48000
	int inRate = static_cast<int>(std::lround(freq));
	if (inRate != 44100 && inRate != 48000 && inRate > 0) {
		const int to = 48000;
		const size_t outFrames = static_cast<size_t>(static_cast<double>(frames) * to / inRate);
		std::vector<int16_t> rs(outFrames * outCh);
		for (size_t i = 0; i < outFrames; i++) {
			const double src = static_cast<double>(i) * inRate / to;
			const size_t a = static_cast<size_t>(src);
			const size_t b = std::min(a + 1, frames - 1);
			const double t = src - a;
			for (int c = 0; c < outCh; c++)
				rs[i * outCh + c] = static_cast<int16_t>(mix[a * outCh + c] * (1.0 - t) + mix[b * outCh + c] * t);
		}
		mix.swap(rs);
		inRate = to;
	}
	out.swap(mix); rate = inRate; chans = outCh;
	return true;
}

// v0.56.1: un archivo de sonido al ritmo (sr) y canales (ch) del video
bool decodeTo(const std::string& path, std::vector<int16_t>& out, int sr, int ch, std::string& why) {
	std::vector<int16_t> pcm;
	int r = 0, c = 0;
	if (!decodeSong(path, pcm, r, c, why) || r <= 0 || c <= 0) return false;
	const size_t frames = pcm.size() / c;
	// canales
	std::vector<int16_t> chd(frames * ch);
	for (size_t i = 0; i < frames; i++) {
		for (int k = 0; k < ch; k++) chd[i * ch + k] = pcm[i * c + std::min(k, c - 1)];
	}
	// ritmo
	if (r == sr) { out.swap(chd); return true; }
	const size_t outFrames = static_cast<size_t>(static_cast<double>(frames) * sr / r);
	out.assign(outFrames * ch, 0);
	for (size_t i = 0; i < outFrames; i++) {
		const double src = static_cast<double>(i) * r / sr;
		const size_t a = std::min(static_cast<size_t>(src), frames - 1);
		const size_t b = std::min(a + 1, frames - 1);
		const double t = src - static_cast<double>(a);
		for (int k = 0; k < ch; k++) out[i * ch + k] = static_cast<int16_t>(chd[a * ch + k] * (1.0 - t) + chd[b * ch + k] * t);
	}
	return true;
}

bool writeAudioUntil(double t) {
	if (!S.audio) return true;
	const int64_t target = static_cast<int64_t>(t * S.sr);
	const int64_t songFrames = static_cast<int64_t>(S.pcm.size() / S.ch);
	std::vector<int32_t> acc;
	while (S.written < target) {
		const int64_t n = std::min<int64_t>(target - S.written, S.sr / 10);
		const DWORD bytes = static_cast<DWORD>(n * S.ch * 2);
		IMFMediaBuffer* buf = nullptr;
		if (FAILED(MFCreateMemoryBuffer(bytes, &buf))) return false;
		BYTE* p = nullptr;
		buf->Lock(&p, nullptr, nullptr);
		int16_t* o = reinterpret_cast<int16_t*>(p);
		// cancion (con su volumen) + sonidos sueltos encima
		acc.assign(static_cast<size_t>(n * S.ch), 0);
		for (int64_t i = 0; i < n; i++) {
			const int64_t g = S.written + i - S.silence + S.songFrom;
			const bool in = S.written + i >= S.silence && g >= 0 && g < songFrames;
			if (!in) continue;
			for (int c = 0; c < S.ch; c++) acc[static_cast<size_t>(i * S.ch + c)] = static_cast<int32_t>(std::lround(S.pcm[static_cast<size_t>(g * S.ch + c)] * S.musicGain));
		}
		for (auto& sd : S.snds) {
			const int64_t len = static_cast<int64_t>(sd.pcm->size() / S.ch);
			const int64_t from = std::max<int64_t>(sd.at, S.written), to = std::min<int64_t>(sd.at + len, S.written + n);
			for (int64_t q = from; q < to; q++) {
				const int64_t i = q - S.written, k = q - sd.at;
				for (int c = 0; c < S.ch; c++) acc[static_cast<size_t>(i * S.ch + c)] += static_cast<int32_t>(std::lround((*sd.pcm)[static_cast<size_t>(k * S.ch + c)] * sd.gain));
			}
		}
		for (size_t i = 0; i < acc.size(); i++) o[i] = static_cast<int16_t>(std::clamp<int32_t>(acc[i], -32768, 32767));
		// los que ya sonaron enteros se quitan
		const int64_t end = S.written + n;
		S.snds.erase(std::remove_if(S.snds.begin(), S.snds.end(), [&](const State::Snd& sd) { return sd.at + static_cast<int64_t>(sd.pcm->size() / S.ch) <= end; }), S.snds.end());
		buf->Unlock();
		buf->SetCurrentLength(bytes);
		IMFSample* smp = nullptr;
		MFCreateSample(&smp);
		smp->AddBuffer(buf);
		smp->SetSampleTime(S.written * 10000000LL / S.sr);
		smp->SetSampleDuration(n * 10000000LL / S.sr);
		const HRESULT h = S.w->WriteSample(S.as, smp);
		rel(smp); rel(buf);
		if (FAILED(h)) { S.err = hr("audio", h); return false; }
		S.written += n;
	}
	return true;
}

// ------------------------------------------------------------------ video
bool makeWriter(const Config& cfg, bool hw, bool nv12, std::string& why) {
	IMFAttributes* at = nullptr;
	MFCreateAttributes(&at, 2);
	at->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, hw ? TRUE : FALSE);
	HRESULT h = MFCreateSinkWriterFromURL(cfg.path.wstring().c_str(), nullptr, at, &S.w);
	rel(at);
	if (FAILED(h) || !S.w) { why = hr("no se pudo crear el archivo", h); return false; }

	IMFMediaType* out = nullptr;
	MFCreateMediaType(&out);
	out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
	out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
	out->SetUINT32(MF_MT_AVG_BITRATE, cfg.bitrate);
	out->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
	out->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
	out->SetUINT32(MF_MT_MPEG2_LEVEL, eAVEncH264VLevel5_2);
	MFSetAttributeSize(out, MF_MT_FRAME_SIZE, cfg.width, cfg.height);
	MFSetAttributeRatio(out, MF_MT_FRAME_RATE, cfg.fps, 1);
	MFSetAttributeRatio(out, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
	h = S.w->AddStream(out, &S.vs);
	rel(out);
	if (FAILED(h)) { why = hr("H.264 no disponible", h); rel(S.w); return false; }

	IMFMediaType* in = nullptr;
	MFCreateMediaType(&in);
	in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
	in->SetGUID(MF_MT_SUBTYPE, nv12 ? MFVideoFormat_NV12 : MFVideoFormat_RGB32);
	in->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
	in->SetUINT32(MF_MT_DEFAULT_STRIDE, nv12 ? cfg.width : cfg.width * 4);
	in->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, TRUE);
	in->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
	in->SetUINT32(MF_MT_SAMPLE_SIZE, nv12 ? cfg.width * cfg.height * 3 / 2 : cfg.width * cfg.height * 4);
	if (nv12) {
		in->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
		in->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
	}
	MFSetAttributeSize(in, MF_MT_FRAME_SIZE, cfg.width, cfg.height);
	MFSetAttributeRatio(in, MF_MT_FRAME_RATE, cfg.fps, 1);
	MFSetAttributeRatio(in, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
	h = S.w->SetInputMediaType(S.vs, in, nullptr);
	rel(in);
	if (FAILED(h)) { why = hr(nv12 ? "entrada NV12" : "entrada RGB32", h); rel(S.w); return false; }

	if (S.audio) {
		IMFMediaType* aout = nullptr;
		MFCreateMediaType(&aout);
		aout->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
		aout->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
		aout->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
		aout->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, S.sr);
		aout->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, S.ch);
		aout->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000);
		h = S.w->AddStream(aout, &S.as);
		rel(aout);
		IMFMediaType* ain = nullptr;
		if (SUCCEEDED(h)) {
			MFCreateMediaType(&ain);
			ain->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
			ain->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
			ain->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
			ain->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, S.sr);
			ain->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, S.ch);
			ain->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, S.ch * 2);
			ain->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, S.sr * S.ch * 2);
			h = S.w->SetInputMediaType(S.as, ain, nullptr);
			rel(ain);
		}
		if (FAILED(h)) { why = hr("audio AAC", h); rel(S.w); return false; }
	}
	h = S.w->BeginWriting();
	if (FAILED(h)) { why = hr("no empezo a escribir", h); rel(S.w); return false; }
	S.nv12 = nv12;
	return true;
}

void toNV12(const uint8_t* src, uint8_t* dst) {
	const int W = S.W, H = S.H;
	uint8_t* Y = dst;
	uint8_t* UV = dst + static_cast<size_t>(W) * H;
	for (int y = 0; y < H; y++) {
		const uint8_t* row = src + static_cast<size_t>(H - 1 - y) * W * 4; // de abajo arriba
		uint8_t* yr = Y + static_cast<size_t>(y) * W;
		for (int x = 0; x < W; x++) {
			const int b = row[x * 4], g = row[x * 4 + 1], r = row[x * 4 + 2];
			yr[x] = static_cast<uint8_t>(16 + ((47 * r + 157 * g + 16 * b + 128) >> 8));
		}
		if ((y & 1) == 0) {
			const uint8_t* row2 = src + static_cast<size_t>(H - 1 - std::min(y + 1, H - 1)) * W * 4;
			uint8_t* uv = UV + static_cast<size_t>(y / 2) * W;
			for (int x = 0; x < W; x += 2) {
				int r = 0, g = 0, b = 0;
				for (const uint8_t* rr : {row, row2})
					for (int k = 0; k < 2; k++) { b += rr[(x + k) * 4]; g += rr[(x + k) * 4 + 1]; r += rr[(x + k) * 4 + 2]; }
				r /= 4; g /= 4; b /= 4;
				uv[x] = static_cast<uint8_t>(std::clamp(128 + ((-26 * r - 87 * g + 112 * b + 128) >> 8), 16, 240));
				uv[x + 1] = static_cast<uint8_t>(std::clamp(128 + ((112 * r - 102 * g - 10 * b + 128) >> 8), 16, 240));
			}
		}
	}
}

} // namespace

bool start(const Config& cfg, std::string& err) {
	if (S.on) finish();
	S = State{};
	S.W = cfg.width; S.H = cfg.height; S.fps = cfg.fps;
	// se cargan al grabar (DELAYLOAD): sin ellas (Windows N sin el Media Feature Pack) no se puede grabar
	if (!LoadLibraryW(L"mfplat.dll") || !LoadLibraryW(L"mfreadwrite.dll")) {
		err = "Windows no tiene Media Foundation (instala el Media Feature Pack)";
		return false;
	}
	HRESULT h = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	S.com = SUCCEEDED(h);
	h = MFStartup(MF_VERSION, MFSTARTUP_FULL);
	if (FAILED(h)) { err = hr("Media Foundation no esta disponible en este Windows", h); return false; }
	S.mf = true;
	S.musicGain = std::clamp(cfg.musicVolume, 0.f, 1.f);
	if (!cfg.audioFile.empty()) {
		std::string why;
		if (decodeSong(cfg.audioFile, S.pcm, S.sr, S.ch, why)) {
			S.audio = true;
			S.silence = static_cast<int64_t>(std::max(0.0, cfg.audioStartAt) * S.sr);
			S.songFrom = static_cast<int64_t>(std::max(0.0, cfg.audioOffset) * S.sr);
		} else {
			log::warn("video: sin la cancion ({})", why);
		}
	}
	if (!S.audio && cfg.wantAudio) { // v0.56.1: sin cancion pero con campanas: pista de audio en silencio
		S.pcm.clear();
		S.sr = 48000; S.ch = 2;
		S.audio = true;
	}
	std::string why;
	const bool tries[4][2] = {{true, false}, {true, true}, {false, false}, {false, true}};
	bool ok = false;
	for (auto& t : tries) {
		if (makeWriter(cfg, t[0], t[1], why)) { ok = true; log::info("video: codificador {} con entrada {}", t[0] ? "por hardware" : "por software", t[1] ? "NV12" : "RGB32"); break; }
		log::warn("video: intento fallido: {}", why);
	}
	if (!ok && S.audio) { // ultimo recurso: sin audio
		S.audio = false;
		for (auto& t : tries) if (makeWriter(cfg, t[0], t[1], why)) { ok = true; break; }
	}
	if (!ok) {
		err = why;
		MFShutdown(); S.mf = false;
		if (S.com) CoUninitialize();
		return false;
	}
	S.on = true;
	return true;
}

bool frame(const uint8_t* src) {
	if (!S.on || !S.w) return false;
	const double tEnd = static_cast<double>(S.n + 1) / S.fps;
	// v0.56.1: el audio va 0.3 s por detras del video, para poder meter las campanas de este cuadro
	if (!writeAudioUntil(std::max(0.0, tEnd - 0.3))) { log::warn("video: {}", S.err); S.audio = false; }
	const DWORD bytes = S.nv12 ? static_cast<DWORD>(S.W * S.H * 3 / 2) : static_cast<DWORD>(S.W * S.H * 4);
	IMFMediaBuffer* buf = nullptr;
	if (FAILED(MFCreateMemoryBuffer(bytes, &buf))) return false;
	BYTE* p = nullptr;
	buf->Lock(&p, nullptr, nullptr);
	if (S.nv12) toNV12(src, p);
	else {
		const size_t stride = static_cast<size_t>(S.W) * 4;
		for (int y = 0; y < S.H; y++) std::memcpy(p + y * stride, src + static_cast<size_t>(S.H - 1 - y) * stride, stride);
	}
	buf->Unlock();
	buf->SetCurrentLength(bytes);
	IMFSample* smp = nullptr;
	MFCreateSample(&smp);
	smp->AddBuffer(buf);
	smp->SetSampleTime(static_cast<LONGLONG>(S.n) * 10000000LL / S.fps);
	smp->SetSampleDuration(10000000LL / S.fps);
	const HRESULT h = S.w->WriteSample(S.vs, smp);
	rel(smp); rel(buf);
	if (FAILED(h)) { S.err = hr("video", h); return false; }
	S.n++;
	return true;
}

int finish() {
	const int n = S.n;
	if (S.w) {
		writeAudioUntil(static_cast<double>(S.n) / S.fps);
		const HRESULT h = S.w->Finalize();
		if (FAILED(h)) log::warn("video: {}", hr("Finalize", h));
		rel(S.w);
	}
	if (S.mf) MFShutdown();
	if (S.com) CoUninitialize();
	S.mf = S.com = false;
	S.on = false;
	std::vector<int16_t>().swap(S.pcm);
	S.snds.clear();
	S.cache.clear();
	return n;
}

void addSound(const std::string& file, double atSeconds, float volume) {
	if (!S.on || !S.audio || file.empty()) return;
	auto it = S.cache.find(file);
	if (it == S.cache.end()) {
		std::vector<int16_t> pcm;
		std::string why;
		if (!decodeTo(file, pcm, S.sr, S.ch, why)) log::warn("video: no se pudo leer el sonido {} ({})", file, why);
		it = S.cache.emplace(file, std::move(pcm)).first;
	}
	if (it->second.empty()) return;
	const int64_t at = static_cast<int64_t>(std::max(0.0, atSeconds) * S.sr);
	if (at + static_cast<int64_t>(it->second.size() / S.ch) <= S.written) return; // ya paso
	S.snds.push_back({&it->second, at, std::clamp(volume, 0.f, 1.f)});
}

bool active() { return S.on; }
int frames() { return S.n; }
std::string lastError() { return S.err; }

std::filesystem::path videosDir() {
	PWSTR p = nullptr;
	std::filesystem::path base;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos, 0, nullptr, &p)) && p) base = p;
	if (p) CoTaskMemFree(p);
	if (base.empty()) {
		if (const wchar_t* up = _wgetenv(L"USERPROFILE")) base = std::filesystem::path(up) / L"Videos";
		else base = std::filesystem::current_path();
	}
	return base / L"FP Counter";
}

}
