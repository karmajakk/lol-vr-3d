// lol-vr-3d — audio_out.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

aaudio_data_callback_result_t audioCallback(AAudioStream *, void *, void *audioData, int32_t numFrames) {
	// (par morceaux : les places du son 3D lues en même temps que le son du jeu)
	static int16_t slots[1024 * lolvr::kSpatialSlots];
	int16_t *out = (int16_t *)audioData;
	for (int32_t done = 0; done < numFrames;) {
		const int32_t n = numFrames - done < 1024 ? numFrames - done : 1024;
		CoreHost::get().readAudio(out + done * 2, (size_t)n, slots);
		// Ancre le son du jeu à l'écran et ajoute l'ambiance de la pièce.
		Ambience::get().process(out + done * 2, (size_t)n);
		// Le son 3D : les bruitages venus d'une case, autour du joueur.
		lolvr::Spatial::get().process(out + done * 2, slots, (size_t)n);
		done += n;
	}
	return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

AAudioStream *startAudio(int sampleRate) {
	Ambience::get().setSampleRate(sampleRate);
	AAudioStreamBuilder *builder = nullptr;
	if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK || !builder)
		return nullptr;
	AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
	AAudioStreamBuilder_setSampleRate(builder, sampleRate);
	AAudioStreamBuilder_setChannelCount(builder, 2);
	AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
	AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
	AAudioStreamBuilder_setDataCallback(builder, audioCallback, nullptr);
	AAudioStream *stream = nullptr;
	aaudio_result_t res = AAudioStreamBuilder_openStream(builder, &stream);
	AAudioStreamBuilder_delete(builder);
	if (res != AAUDIO_OK || !stream) {
		LOGE("ouverture du son impossible : %d", (int)res);
		return nullptr;
	}
	AAudioStream_requestStart(stream);
	return stream;
}

// (1.8.1) Le son n'a plus de sortie : jamais ouverte, ou coupée par le casque (des écouteurs branchés ou
// débranchés). Android arrête alors le flux pour de bon : il faut en ouvrir un autre.
bool audioLost(AAudioStream *stream) {
	return !stream || AAudioStream_getState(stream) == AAUDIO_STREAM_STATE_DISCONNECTED;
}

void stopAudio(AAudioStream *&stream) {
	if (!stream)
		return;
	AAudioStream_requestStop(stream);
	AAudioStream_close(stream);
	stream = nullptr;
}

} // namespace lolvrapp
