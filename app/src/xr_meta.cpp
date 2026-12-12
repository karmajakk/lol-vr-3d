// lol-vr-3d — xr_meta.cpp (voir app.h)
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

} // namespace lolvrapp
