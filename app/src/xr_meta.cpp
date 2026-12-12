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

// Les extensions propres à Meta que le casque propose : la réalité mixte (XR_FB_passthrough).
void metaPickExtensions(App &app, const std::vector<XrExtensionProperties> &offered, std::vector<const char *> &enable) {
	for (const XrExtensionProperties &p : offered)
		if (!strcmp(p.extensionName, XR_FB_PASSTHROUGH_EXTENSION_NAME)) {
			enable.push_back(XR_FB_PASSTHROUGH_EXTENSION_NAME);
			app.metaPassthroughExt = true;
		}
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
	static XrCompositionLayerPassthroughFB layer{XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB};
	layer.flags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
	layer.space = XR_NULL_HANDLE;
	layer.layerHandle = app.passthroughLayer;
	return (const XrCompositionLayerBaseHeader *)&layer;
}

} // namespace lolvrapp
