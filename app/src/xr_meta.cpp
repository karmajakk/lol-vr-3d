// lol-vr-3d — xr_meta.cpp (voir app.h) : ce qui est propre aux casques Meta. Le reste de l'application
// ne parle qu'OpenXR standard ; un portage vers un autre casque autonome (Pico, Android XR...) se
// ferait ici : ses manettes, et sa réalité mixte s'il en a une.
#include "app.h"

namespace lolvrapp {

// Réalité mixte : facultative. En cas d'échec, l'application garde simplement la bibliothèque.
void initPassthrough(App &app) {
	struct Fn {
		const char *name;
		PFN_xrVoidFunction *ptr;
	};
	const Fn fns[] = {
		{"xrCreatePassthroughFB", (PFN_xrVoidFunction *)&app.xrCreatePassthroughFB},
		{"xrPassthroughStartFB", (PFN_xrVoidFunction *)&app.xrPassthroughStartFB},
		{"xrPassthroughPauseFB", (PFN_xrVoidFunction *)&app.xrPassthroughPauseFB},
		{"xrCreatePassthroughLayerFB", (PFN_xrVoidFunction *)&app.xrCreatePassthroughLayerFB},
		{"xrPassthroughLayerResumeFB", (PFN_xrVoidFunction *)&app.xrPassthroughLayerResumeFB},
		{"xrPassthroughLayerPauseFB", (PFN_xrVoidFunction *)&app.xrPassthroughLayerPauseFB},
	};
	for (const Fn &f : fns) {
		if (XR_FAILED(xrGetInstanceProcAddr(app.instance, f.name, f.ptr)) || !*f.ptr) {
			LOGW("réalité mixte indisponible : %s manquant", f.name);
			return;
		}
	}
	if (XR_FAILED(xrGetInstanceProcAddr(app.instance, "xrPassthroughLayerSetStyleFB", (PFN_xrVoidFunction *)&app.xrPassthroughLayerSetStyleFB)))
		app.xrPassthroughLayerSetStyleFB = nullptr; // (1.38) sans elle, la pièce garde sa lumière
	XrPassthroughCreateInfoFB ptInfo{XR_TYPE_PASSTHROUGH_CREATE_INFO_FB};
	XrResult res = app.xrCreatePassthroughFB(app.session, &ptInfo, &app.passthrough);
	if (XR_FAILED(res)) {
		LOGW("réalité mixte indisponible : xrCreatePassthroughFB (%d)", (int)res);
		return;
	}
	XrPassthroughLayerCreateInfoFB layerInfo{XR_TYPE_PASSTHROUGH_LAYER_CREATE_INFO_FB};
	layerInfo.passthrough = app.passthrough;
	layerInfo.purpose = XR_PASSTHROUGH_LAYER_PURPOSE_RECONSTRUCTION_FB;
	res = app.xrCreatePassthroughLayerFB(app.session, &layerInfo, &app.passthroughLayer);
	if (XR_FAILED(res)) {
		LOGW("réalité mixte indisponible : xrCreatePassthroughLayerFB (%d)", (int)res);
		return;
	}
	app.passthroughSupported = true;
	LOGI("réalité mixte disponible");
}

// Allume ou éteint les caméras du casque selon le décor choisi.
void setPassthrough(App &app, bool on) {
	if (!app.passthroughSupported || on == app.passthroughActive)
		return;
	if (on) {
		XrResult res = app.xrPassthroughStartFB(app.passthrough);
		if (XR_SUCCEEDED(res))
			res = app.xrPassthroughLayerResumeFB(app.passthroughLayer);
		if (XR_FAILED(res)) {
			LOGW("démarrage de la réalité mixte impossible (%d)", (int)res);
			app.passthroughSupported = false;
			return;
		}
	} else {
		app.xrPassthroughLayerPauseFB(app.passthroughLayer);
		app.xrPassthroughPauseFB(app.passthrough);
	}
	app.passthroughActive = on;
}

// Les extensions propres à Meta que le casque propose : la réalité mixte (XR_FB_passthrough), le modèle des manettes (1.27).
void metaPickExtensions(App &app, const std::vector<XrExtensionProperties> &offered, std::vector<const char *> &enable) {
	for (const XrExtensionProperties &p : offered)
		if (!strcmp(p.extensionName, XR_FB_PASSTHROUGH_EXTENSION_NAME)) {
			enable.push_back(XR_FB_PASSTHROUGH_EXTENSION_NAME);
			app.metaPassthroughExt = true;
		} else if (!strcmp(p.extensionName, XR_FB_RENDER_MODEL_EXTENSION_NAME)) {
			enable.push_back(XR_FB_RENDER_MODEL_EXTENSION_NAME);
			app.renderModelExt = true;
		}
}

// (1.27) Les deux manettes tenues, telles que le casque les donne. Hors du fil des images : c'est long.
static void loadControllers(XrInstance instance, XrSession session, App::ControllerJob &job) {
	auto say = [&](const char *fmt, auto... args) {
		char line[256];
		snprintf(line, sizeof(line), fmt, args...);
		job.notes += line;
		job.notes += "\n";
		LOGI("manettes 3D : %s", line);
	};
	PFN_xrEnumerateRenderModelPathsFB enumerate = nullptr;
	PFN_xrGetRenderModelPropertiesFB properties = nullptr;
	PFN_xrLoadRenderModelFB load = nullptr;
	xrGetInstanceProcAddr(instance, "xrEnumerateRenderModelPathsFB", (PFN_xrVoidFunction *)&enumerate);
	xrGetInstanceProcAddr(instance, "xrGetRenderModelPropertiesFB", (PFN_xrVoidFunction *)&properties);
	xrGetInstanceProcAddr(instance, "xrLoadRenderModelFB", (PFN_xrVoidFunction *)&load);
	if (!enumerate || !properties || !load) {
		say("%s", "fonctions absentes");
		return;
	}
	// (la liste d'abord : le casque l'exige avant toute autre question)
	uint32_t count = 0;
	XrResult res = enumerate(session, 0, &count, nullptr);
	if (XR_FAILED(res) || count == 0 || count > 256) {
		say("aucun modèle proposé (%d, %u)", (int)res, count);
		return;
	}
	std::vector<XrRenderModelPathInfoFB> paths(count, XrRenderModelPathInfoFB{XR_TYPE_RENDER_MODEL_PATH_INFO_FB});
	res = enumerate(session, count, &count, paths.data());
	if (XR_FAILED(res)) {
		say("liste refusée (%d)", (int)res);
		return;
	}
	for (int h = 0; h < 2; h++) {
		const char *name = h == 0 ? "/model_fb/controller/left" : "/model_fb/controller/right";
		XrPath path = XR_NULL_PATH;
		bool listed = false;
		if (XR_SUCCEEDED(xrStringToPath(instance, name, &path)))
			for (const XrRenderModelPathInfoFB &p : paths)
				listed |= p.path == path;
		if (!listed) {
			say("%s : absent de la liste", name);
			continue;
		}
		XrRenderModelCapabilitiesRequestFB can{XR_TYPE_RENDER_MODEL_CAPABILITIES_REQUEST_FB};
		can.flags = XR_RENDER_MODEL_SUPPORTS_GLTF_2_0_SUBSET_1_BIT_FB | XR_RENDER_MODEL_SUPPORTS_GLTF_2_0_SUBSET_2_BIT_FB;
		XrRenderModelPropertiesFB props{XR_TYPE_RENDER_MODEL_PROPERTIES_FB};
		props.next = &can;
		res = properties(session, path, &props);
		if (XR_FAILED(res) || res == XR_RENDER_MODEL_UNAVAILABLE_FB || props.modelKey == XR_NULL_RENDER_MODEL_KEY_FB) {
			say("%s : pas de modèle (%d)", name, (int)res);
			continue;
		}
		XrRenderModelLoadInfoFB info{XR_TYPE_RENDER_MODEL_LOAD_INFO_FB};
		info.modelKey = props.modelKey;
		XrRenderModelBufferFB buf{XR_TYPE_RENDER_MODEL_BUFFER_FB};
		res = load(session, &info, &buf);
		if (XR_FAILED(res) || buf.bufferCountOutput == 0 || buf.bufferCountOutput > (64u << 20)) {
			say("%s : modèle refusé (%d, %u octets)", name, (int)res, buf.bufferCountOutput);
			continue;
		}
		std::vector<uint8_t> glb(buf.bufferCountOutput);
		buf.bufferCapacityInput = (uint32_t)glb.size();
		buf.buffer = glb.data();
		res = load(session, &info, &buf);
		if (XR_FAILED(res) || res == XR_RENDER_MODEL_UNAVAILABLE_FB) {
			say("%s : lecture refusée (%d)", name, (int)res);
			continue;
		}
		glb.resize(buf.bufferCountOutput < glb.size() ? buf.bufferCountOutput : glb.size());
		props.modelName[XR_MAX_RENDER_MODEL_NAME_SIZE_FB - 1] = 0;
		std::string why;
		job.ok[h] = lolvr::loadModel(glb.data(), glb.size(), job.model[h], why);
		say("%s : « %s », version %u, sorte %d, %u octets, %s", name, props.modelName, props.modelVersion, (int)props.flags, (unsigned)glb.size(), job.ok[h] ? "lu" : why.c_str());
		if (job.ok[h])
			job.known[h] = lolvr::findControllerPieces(job.model[h], h);
		job.notes += job.model[h].notes;
		if (!job.ok[h])
			continue;
		for (size_t i = 0; i < job.model[h].images.size(); i++) {
			bool used = false;
			for (const lolvr::Model3D::Part &p : job.model[h].parts)
				used |= p.image == (int)i;
			lolvr::Model3D::Image &img = job.model[h].images[i];
			why.clear();
			if (used && !lolvr::decodeModelImage(img, 1024, why))
				say("  image %d : %s", (int)i, why.c_str());
			else if (used)
				say("  image %d : %d x %d", (int)i, img.w, img.h);
			img.file.clear();
			img.file.shrink_to_fit();
		}
		job.notes += lolvr::controllerPaintNotes(job.model[h]);
	}
}

void updateControllerModels(App &app) {
	if (app.controllerJob) {
		if (!app.controllerJob->done)
			return;
		app.controllerJob->thread.join();
		app.controllerNotes = app.controllerJob->notes;
		for (int h = 0; h < 2; h++)
			if (app.controllerJob->ok[h]) {
				app.scene.setController(h, app.controllerJob->model[h]);
				app.controllerReady[h] = true;
				app.controllerKnown[h] = app.controllerJob->known[h];
			}
		app.controllerJob.reset();
	}
	// Une manette manquante (éteinte ?) : redemandée à la prochaine ouverture de la page, pas à chaque image.
	if (!app.controlsShown) {
		app.controllerTried = false;
		return;
	}
	if (app.controllerTried || (app.controllerReady[0] && app.controllerReady[1]))
		return;
	app.controllerTried = true;
	if (!app.renderModelExt) {
		app.controllerNotes = "le casque ne propose pas ses modèles (XR_FB_render_model)\n";
		return;
	}
	app.controllerJob = std::make_unique<App::ControllerJob>();
	App::ControllerJob *job = app.controllerJob.get();
	job->thread = std::thread([job, instance = app.instance, session = app.session]() {
		loadControllers(instance, session, *job);
		job->done = true;
	});
}

void stopControllerModels(App &app) {
	if (app.controllerJob && app.controllerJob->thread.joinable())
		app.controllerJob->thread.join();
	app.controllerJob.reset();
}

// Les boutons des manettes Touch (Quest), pour les actions de l'application.
bool suggestMetaTouchBindings(App &app, const std::vector<XrActionSuggestedBinding> &bindings) {
	XrPath profile = XR_NULL_PATH;
	XR_CHECK(xrStringToPath(app.instance, "/interaction_profiles/oculus/touch_controller", &profile));
	XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
	suggested.interactionProfile = profile;
	suggested.suggestedBindings = bindings.data();
	suggested.countSuggestedBindings = (uint32_t)bindings.size();
	XR_CHECK(xrSuggestInteractionProfileBindings(app.instance, &suggested));
	return true;
}

// Le calque de la vraie pièce (réalité mixte), au fond de l'image ; nul s'il n'y en a pas.
const XrCompositionLayerBaseHeader *metaPassthroughLayer(App &app) {
	if (!app.passthroughLayer)
		return nullptr;
	// (1.38) La pièce assombrie (Confort, « Pièce ») : son calque, au fond, laisse voir le noir ; l'écran et les fenêtres
	// sont dans d'autres calques et gardent leur lumière.
	if (app.comfort.roomDim != app.roomDimSet && app.xrPassthroughLayerSetStyleFB) {
		app.roomDimSet = app.comfort.roomDim; // (une seule fois, même en cas d'échec)
		XrPassthroughStyleFB style{XR_TYPE_PASSTHROUGH_STYLE_FB};
		style.textureOpacityFactor = 1.0f - 0.1f * (float)app.comfort.roomDim;
		const XrResult res = app.xrPassthroughLayerSetStyleFB(app.passthroughLayer, &style);
		if (XR_FAILED(res))
			LOGW("pièce assombrie : refusé (%d)", (int)res);
	}
	static XrCompositionLayerPassthroughFB layer{XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB};
	layer.flags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
	layer.space = XR_NULL_HANDLE;
	layer.layerHandle = app.passthroughLayer;
	return (const XrCompositionLayerBaseHeader *)&layer;
}

} // namespace lolvrapp
