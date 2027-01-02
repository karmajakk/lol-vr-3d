// lol-vr-3d — mic.cpp (voir app.h)
// La voix du joueur après le geste « bug ». Application d'essai seulement : le mod publié ne contient rien de ce fichier et ne
// demande pas le micro. Le son reste dans le casque, dans le paquet du bug ; rien ici ne l'envoie.
#include "app.h"

#include <chrono>

#if LOLVR_ESSAI

namespace lolvrapp {

static const int kMicSeconds = 20;

static void micRun(MicClip &c) {
	AAudioStreamBuilder *builder = nullptr;
	if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK || !builder) {
		c.error = "AAudio";
		return;
	}
	AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_INPUT);
	AAudioStreamBuilder_setSampleRate(builder, 16000);
	AAudioStreamBuilder_setChannelCount(builder, 1);
	AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
	AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
	AAudioStreamBuilder_setInputPreset(builder, AAUDIO_INPUT_PRESET_VOICE_RECOGNITION);
	AAudioStream *stream = nullptr;
	aaudio_result_t res = AAudioStreamBuilder_openStream(builder, &stream);
	AAudioStreamBuilder_delete(builder);
	if (res != AAUDIO_OK || !stream) {
		c.error = std::string("ouverture : ") + AAudio_convertResultToText(res);
		return;
	}
	const int rate = AAudioStream_getSampleRate(stream), channels = AAudioStream_getChannelCount(stream);
	if (rate < 8000 || rate > 192000 || channels < 1 || channels > 8 || AAudioStream_getFormat(stream) != AAUDIO_FORMAT_PCM_I16) {
		c.error = "format du micro inattendu";
	} else if ((res = AAudioStream_requestStart(stream)) != AAUDIO_OK) {
		c.error = std::string("démarrage : ") + AAudio_convertResultToText(res);
	} else {
		c.rate = rate;
		const size_t want = (size_t)rate * kMicSeconds;
		c.samples.reserve(want);
		std::vector<int16_t> buf((size_t)(rate / 10) * channels);
		const double until = nowSeconds() + kMicSeconds + 3.0;
		while (c.samples.size() < want && !c.stop && nowSeconds() < until) {
			const aaudio_result_t n = AAudioStream_read(stream, buf.data(), rate / 10, 200000000LL);
			if (n < 0) {
				c.error = std::string("lecture : ") + AAudio_convertResultToText(n);
				break;
			}
			if (n > 0)
				c.state = MicClip::kListening;
			for (int i = 0; i < n && c.samples.size() < want; i++)
				c.samples.push_back(buf[(size_t)i * channels]);
		}
		AAudioStream_requestStop(stream);
	}
	AAudioStream_close(stream);
}

std::shared_ptr<MicClip> micStart(std::shared_ptr<MicClip> before) {
	if (before)
		before->stop = true;
	auto clip = std::make_shared<MicClip>();
	std::thread([clip, before]() {
		for (int i = 0; before && i < 100 && before->state < MicClip::kDone; i++) // (le micro du geste d'avant se ferme d'abord)
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		micRun(*clip);
		LOGI("voix : %zu échantillons à %d Hz %s", clip->samples.size(), clip->rate, clip->error.c_str());
		clip->state = clip->samples.empty() ? MicClip::kFailed : MicClip::kDone;
	}).detach();
	return clip;
}

// L'accord du joueur, demandé par Android une seule fois (au premier lancement).
void micAskPermission(ANativeActivity *activity) {
	JNIEnv *env = nullptr;
	if (activity->vm->GetEnv((void **)&env, JNI_VERSION_1_6) != JNI_OK || !env)
		return;
	env->PushLocalFrame(16);
	jclass cls = env->GetObjectClass(activity->clazz);
	jmethodID check = env->GetMethodID(cls, "checkSelfPermission", "(Ljava/lang/String;)I");
	jmethodID ask = env->GetMethodID(cls, "requestPermissions", "([Ljava/lang/String;I)V");
	if (check && ask) {
		jstring name = env->NewStringUTF("android.permission.RECORD_AUDIO");
		const int granted = env->CallIntMethod(activity->clazz, check, name); // (0 : accordé)
		LOGI("micro : %s", granted == 0 ? "accordé" : "demandé");
		if (granted != 0 && !env->ExceptionCheck())
			env->CallVoidMethod(activity->clazz, ask, env->NewObjectArray(1, env->FindClass("java/lang/String"), name), 1);
	}
	if (env->ExceptionCheck())
		env->ExceptionClear();
	env->PopLocalFrame(nullptr);
}

} // namespace lolvrapp

#endif // LOLVR_ESSAI
