// lol-vr-3d — xr_platform.cpp (voir app.h)
#include "app.h"

namespace lolvrapp {

GLuint compileShader(GLenum type, const char *src) {
	GLuint s = glCreateShader(type);
	glShaderSource(s, 1, &src, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[1024] = {0};
		glGetShaderInfoLog(s, sizeof(log) - 1, nullptr, log);
		LOGE("erreur de shader : %s", log);
	}
	return s;
}

GLuint linkProgram(const char *vs, const char *fs) {
	GLuint p = glCreateProgram();
	GLuint v = compileShader(GL_VERTEX_SHADER, vs);
	GLuint f = compileShader(GL_FRAGMENT_SHADER, fs);
	glAttachShader(p, v);
	glAttachShader(p, f);
	glLinkProgram(p);
	GLint ok = 0;
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[1024] = {0};
		glGetProgramInfoLog(p, sizeof(log) - 1, nullptr, log);
		LOGE("erreur de liaison : %s", log);
	}
	glDeleteShader(v);
	glDeleteShader(f);
	return p;
}

// Copie l'image du jeu vers le calque quad, avec un agrandissement net (« sharp bilinear »).
const char *kBlitVs = R"(#version 300 es
out vec2 vUv;
void main() {
	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
	vUv = vec2(p.x, 1.0 - p.y);
	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

const char *kBlitFs = R"(#version 300 es
precision highp float;
uniform sampler2D uTex;
uniform vec2 uTexSize;
uniform vec2 uOutSize;
uniform vec4 uRect; // portion copiée, en pixels de l'image du jeu : x, y, largeur, hauteur
uniform float uGamma; // la luminosité (le confort)
in vec2 vUv;
out vec4 oColor;
void main() {
	vec2 texel = uRect.xy + vUv * uRect.zw;
	vec2 i = floor(texel);
	vec2 f = texel - i;
	vec2 scale = max(uOutSize / uRect.zw, vec2(1.0));
	vec2 region = 0.5 - 0.5 / scale;
	vec2 c = f - 0.5;
	vec2 fpp = (c - clamp(c, -region, region)) * scale + 0.5;
	vec2 p = clamp(i + fpp, uRect.xy + 0.5, uRect.xy + uRect.zw - 0.5);
	oColor = vec4(pow(texture(uTex, p / uTexSize).rgb, vec3(uGamma)), 1.0);
}
)";

bool initEgl(Egl &egl) {
	egl.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (egl.display == EGL_NO_DISPLAY || !eglInitialize(egl.display, nullptr, nullptr)) {
		LOGE("eglInitialize a échoué");
		return false;
	}
	const EGLint configAttribs[] = {
		EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
		EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_SAMPLES, 0,
		EGL_NONE};
	EGLint count = 0;
	if (!eglChooseConfig(egl.display, configAttribs, &egl.config, 1, &count) || count < 1) {
		LOGE("eglChooseConfig a échoué");
		return false;
	}
	const EGLint contextAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
	egl.context = eglCreateContext(egl.display, egl.config, EGL_NO_CONTEXT, contextAttribs);
	if (egl.context == EGL_NO_CONTEXT) {
		LOGE("eglCreateContext a échoué : 0x%x", eglGetError());
		return false;
	}
	const EGLint surfaceAttribs[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
	egl.surface = eglCreatePbufferSurface(egl.display, egl.config, surfaceAttribs);
	if (egl.surface == EGL_NO_SURFACE) {
		LOGE("eglCreatePbufferSurface a échoué : 0x%x", eglGetError());
		return false;
	}
	if (!eglMakeCurrent(egl.display, egl.surface, egl.surface, egl.context)) {
		LOGE("eglMakeCurrent a échoué : 0x%x", eglGetError());
		return false;
	}
	return true;
}

bool createSwapchain(App &app, int32_t width, int32_t height, Swapchain &out) {
	XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
	info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
	info.format = app.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
	info.sampleCount = 1;
	info.width = (uint32_t)width;
	info.height = (uint32_t)height;
	info.faceCount = 1;
	info.arraySize = 1;
	info.mipCount = 1;
	XR_CHECK(xrCreateSwapchain(app.session, &info, &out.handle));
	out.width = width;
	out.height = height;
	uint32_t count = 0;
	XR_CHECK(xrEnumerateSwapchainImages(out.handle, 0, &count, nullptr));
	out.images.assign(count, XrSwapchainImageOpenGLESKHR{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});
	XR_CHECK(xrEnumerateSwapchainImages(out.handle, count, &count, (XrSwapchainImageBaseHeader *)out.images.data()));
	return true;
}

bool createAction(App &app, XrAction &action, const char *name, const char *label, XrActionType type, bool perHand) {
	XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
	strncpy(info.actionName, name, XR_MAX_ACTION_NAME_SIZE - 1);
	strncpy(info.localizedActionName, label, XR_MAX_LOCALIZED_ACTION_NAME_SIZE - 1);
	info.actionType = type;
	if (perHand) {
		info.countSubactionPaths = 2;
		info.subactionPaths = app.handPaths;
	}
	XR_CHECK(xrCreateAction(app.actionSet, &info, &action));
	return true;
}

bool initActions(App &app) {
	XR_CHECK(xrStringToPath(app.instance, "/user/hand/left", &app.handPaths[kLeft]));
	XR_CHECK(xrStringToPath(app.instance, "/user/hand/right", &app.handPaths[kRight]));

	XrActionSetCreateInfo setInfo{XR_TYPE_ACTION_SET_CREATE_INFO};
	strcpy(setInfo.actionSetName, "jeu");
	strcpy(setInfo.localizedActionSetName, "Jeu");
	XR_CHECK(xrCreateActionSet(app.instance, &setInfo, &app.actionSet));

	if (!createAction(app, app.aimAction, "viser", "Viser", XR_ACTION_TYPE_POSE_INPUT, true) ||
	    !createAction(app, app.triggerAction, "clic_gauche", "Clic gauche", XR_ACTION_TYPE_FLOAT_INPUT, true) ||
	    !createAction(app, app.squeezeAction, "clic_droit", "Clic droit", XR_ACTION_TYPE_FLOAT_INPUT, true) ||
	    !createAction(app, app.stickAction, "joystick", "Joystick", XR_ACTION_TYPE_VECTOR2F_INPUT, true) ||
	    !createAction(app, app.stickClickAction, "clic_joystick", "Clic du joystick", XR_ACTION_TYPE_BOOLEAN_INPUT, true) ||
	    !createAction(app, app.aAction, "bouton_a", "Bouton A", XR_ACTION_TYPE_BOOLEAN_INPUT, false) ||
	    !createAction(app, app.bAction, "bouton_b", "Bouton B", XR_ACTION_TYPE_BOOLEAN_INPUT, false) ||
	    !createAction(app, app.xAction, "bouton_x", "Bouton X", XR_ACTION_TYPE_BOOLEAN_INPUT, false) ||
	    !createAction(app, app.yAction, "bouton_y", "Bouton Y", XR_ACTION_TYPE_BOOLEAN_INPUT, false) ||
	    !createAction(app, app.menuAction, "bouton_menu", "Bouton menu", XR_ACTION_TYPE_BOOLEAN_INPUT, false) ||
	    !createAction(app, app.hapticAction, "vibration", "Vibration", XR_ACTION_TYPE_VIBRATION_OUTPUT, true))
		return false;

	struct Binding {
		XrAction action;
		const char *path;
	};
	const Binding table[] = {
		{app.aimAction, "/user/hand/left/input/aim/pose"},
		{app.aimAction, "/user/hand/right/input/aim/pose"},
		{app.triggerAction, "/user/hand/left/input/trigger/value"},
		{app.triggerAction, "/user/hand/right/input/trigger/value"},
		{app.squeezeAction, "/user/hand/left/input/squeeze/value"},
		{app.squeezeAction, "/user/hand/right/input/squeeze/value"},
		{app.stickAction, "/user/hand/left/input/thumbstick"},
		{app.stickAction, "/user/hand/right/input/thumbstick"},
		{app.stickClickAction, "/user/hand/left/input/thumbstick/click"},
		{app.stickClickAction, "/user/hand/right/input/thumbstick/click"},
		{app.aAction, "/user/hand/right/input/a/click"},
		{app.bAction, "/user/hand/right/input/b/click"},
		{app.xAction, "/user/hand/left/input/x/click"},
		{app.yAction, "/user/hand/left/input/y/click"},
		{app.menuAction, "/user/hand/left/input/menu/click"},
		{app.hapticAction, "/user/hand/left/output/haptic"},
		{app.hapticAction, "/user/hand/right/output/haptic"},
	};
	std::vector<XrActionSuggestedBinding> bindings;
	for (const Binding &b : table) {
		XrPath path = XR_NULL_PATH;
		XR_CHECK(xrStringToPath(app.instance, b.path, &path));
		bindings.push_back({b.action, path});
	}
	XrPath profile = XR_NULL_PATH;
	XR_CHECK(xrStringToPath(app.instance, "/interaction_profiles/oculus/touch_controller", &profile));
	XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
	suggested.interactionProfile = profile;
	suggested.suggestedBindings = bindings.data();
	suggested.countSuggestedBindings = (uint32_t)bindings.size();
	XR_CHECK(xrSuggestInteractionProfileBindings(app.instance, &suggested));

	for (int h = 0; h < 2; h++) {
		XrActionSpaceCreateInfo spaceInfo{XR_TYPE_ACTION_SPACE_CREATE_INFO};
		spaceInfo.action = app.aimAction;
		spaceInfo.subactionPath = app.handPaths[h];
		spaceInfo.poseInActionSpace.orientation.w = 1.0f;
		XR_CHECK(xrCreateActionSpace(app.session, &spaceInfo, &app.aimSpaces[h]));
	}

	XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
	attach.countActionSets = 1;
	attach.actionSets = &app.actionSet;
	XR_CHECK(xrAttachSessionActionSets(app.session, &attach));
	return true;
}

bool initXr(App &app) {
	ANativeActivity *activity = app.androidApp->activity;

	// Le chargeur OpenXR d'Android doit être initialisé avant toute autre fonction.
	PFN_xrInitializeLoaderKHR initLoader = nullptr;
	XR_CHECK(xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction *)&initLoader));
	XrLoaderInitInfoAndroidKHR loaderInfo{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
	loaderInfo.applicationVM = activity->vm;
	loaderInfo.applicationContext = activity->clazz;
	XR_CHECK(initLoader((const XrLoaderInitInfoBaseHeaderKHR *)&loaderInfo));

	// Extensions facultatives proposées par le casque
	bool hasPassthrough = false, hasPresence = false;
	{
		uint32_t count = 0;
		if (XR_SUCCEEDED(xrEnumerateInstanceExtensionProperties(nullptr, 0, &count, nullptr)) && count > 0) {
			std::vector<XrExtensionProperties> props(count, XrExtensionProperties{XR_TYPE_EXTENSION_PROPERTIES});
			if (XR_SUCCEEDED(xrEnumerateInstanceExtensionProperties(nullptr, count, &count, props.data()))) {
				for (const XrExtensionProperties &p : props)
				{
					if (!strcmp(p.extensionName, XR_FB_PASSTHROUGH_EXTENSION_NAME))
						hasPassthrough = true;
#ifdef XR_EXT_user_presence
					// Le casque sait quand on l'enlève (capteur de proximité) : le menu du jeu s'ouvre.
					if (!strcmp(p.extensionName, XR_EXT_USER_PRESENCE_EXTENSION_NAME))
						hasPresence = true;
#endif
				}
			}
		}
	}

	std::vector<const char *> extensions = {
		XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,
		XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME,
	};
	if (hasPassthrough)
		extensions.push_back(XR_FB_PASSTHROUGH_EXTENSION_NAME);
#ifdef XR_EXT_user_presence
	if (hasPresence)
		extensions.push_back(XR_EXT_USER_PRESENCE_EXTENSION_NAME);
#endif
	XrInstanceCreateInfoAndroidKHR androidInfo{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
	androidInfo.applicationVM = activity->vm;
	androidInfo.applicationActivity = activity->clazz;
	XrInstanceCreateInfo instanceInfo{XR_TYPE_INSTANCE_CREATE_INFO};
	instanceInfo.next = &androidInfo;
	strcpy(instanceInfo.applicationInfo.applicationName, "Lands of Lore VR 3D");
	instanceInfo.applicationInfo.applicationVersion = 2;
	strcpy(instanceInfo.applicationInfo.engineName, "lol-vr-3d");
	instanceInfo.applicationInfo.engineVersion = 2;
	instanceInfo.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
	instanceInfo.enabledExtensionCount = (uint32_t)extensions.size();
	instanceInfo.enabledExtensionNames = extensions.data();
	XR_CHECK(xrCreateInstance(&instanceInfo, &app.instance));

	XrSystemGetInfo systemInfo{XR_TYPE_SYSTEM_GET_INFO};
	systemInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
	XR_CHECK(xrGetSystem(app.instance, &systemInfo, &app.systemId));
#ifdef XR_EXT_user_presence
	if (hasPresence) {
		XrSystemUserPresencePropertiesEXT presence{XR_TYPE_SYSTEM_USER_PRESENCE_PROPERTIES_EXT};
		XrSystemProperties props{XR_TYPE_SYSTEM_PROPERTIES};
		props.next = &presence;
		if (XR_SUCCEEDED(xrGetSystemProperties(app.instance, app.systemId, &props)))
			app.presenceExt = presence.supportsUserPresence == XR_TRUE;
		LOGI("présence de l'utilisateur : %s", app.presenceExt ? "oui" : "non");
	}
#endif

	// Appel obligatoire avant de créer la session.
	PFN_xrGetOpenGLESGraphicsRequirementsKHR getRequirements = nullptr;
	XR_CHECK(xrGetInstanceProcAddr(app.instance, "xrGetOpenGLESGraphicsRequirementsKHR", (PFN_xrVoidFunction *)&getRequirements));
	XrGraphicsRequirementsOpenGLESKHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
	XR_CHECK(getRequirements(app.instance, app.systemId, &requirements));

	XrGraphicsBindingOpenGLESAndroidKHR binding{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};
	binding.display = app.egl.display;
	binding.config = app.egl.config;
	binding.context = app.egl.context;
	XrSessionCreateInfo sessionInfo{XR_TYPE_SESSION_CREATE_INFO};
	sessionInfo.next = &binding;
	sessionInfo.systemId = app.systemId;
	XR_CHECK(xrCreateSession(app.instance, &sessionInfo, &app.session));

	XrReferenceSpaceCreateInfo spaceInfo{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
	spaceInfo.poseInReferenceSpace.orientation.w = 1.0f;
	spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
	XR_CHECK(xrCreateReferenceSpace(app.session, &spaceInfo, &app.localSpace));
	spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
	XR_CHECK(xrCreateReferenceSpace(app.session, &spaceInfo, &app.viewSpace));
	// L'espace « stage » a son origine au sol : il sert à poser la bibliothèque à la bonne hauteur.
	{
		uint32_t count = 0;
		if (XR_SUCCEEDED(xrEnumerateReferenceSpaces(app.session, 0, &count, nullptr)) && count > 0) {
			std::vector<XrReferenceSpaceType> types(count);
			if (XR_SUCCEEDED(xrEnumerateReferenceSpaces(app.session, count, &count, types.data()))) {
				for (XrReferenceSpaceType t : types) {
					if (t != XR_REFERENCE_SPACE_TYPE_STAGE)
						continue;
					spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
					if (XR_FAILED(xrCreateReferenceSpace(app.session, &spaceInfo, &app.stageSpace)))
						app.stageSpace = XR_NULL_HANDLE;
				}
			}
		}
	}

	if (hasPassthrough)
		initPassthrough(app);

	// Format des images : sRGB si possible (couleurs fidèles et filtrage correct).
	uint32_t formatCount = 0;
	XR_CHECK(xrEnumerateSwapchainFormats(app.session, 0, &formatCount, nullptr));
	std::vector<int64_t> formats(formatCount);
	XR_CHECK(xrEnumerateSwapchainFormats(app.session, formatCount, &formatCount, formats.data()));
	app.srgb = false;
	for (int64_t f : formats)
		if (f == GL_SRGB8_ALPHA8)
			app.srgb = true;
	LOGI("format des images : %s", app.srgb ? "sRGB" : "RGBA8");

	uint32_t viewCount = 0;
	XR_CHECK(xrEnumerateViewConfigurationViews(app.instance, app.systemId, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0, &viewCount, nullptr));
	app.viewConfigs.assign(viewCount, XrViewConfigurationView{XR_TYPE_VIEW_CONFIGURATION_VIEW});
	XR_CHECK(xrEnumerateViewConfigurationViews(app.instance, app.systemId, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, viewCount, &viewCount, app.viewConfigs.data()));
	if (viewCount != 2) {
		LOGE("nombre de vues inattendu : %u", viewCount);
		return false;
	}
	for (int eye = 0; eye < 2; eye++) {
		if (!createSwapchain(app, (int32_t)app.viewConfigs[eye].recommendedImageRectWidth,
		                     (int32_t)app.viewConfigs[eye].recommendedImageRectHeight, app.eyeSwapchains[eye]))
			return false;
	}
	// 1600x1200 = 320x200 agrandi 5x en largeur et 6x en hauteur : pixels nets, format 4:3 d'origine.
	// Une marge noire entoure l'image ; elle reste cachée sous le cadre et évite tout liseré
	// transparent au bord de l'écran quand la tête bouge vite.
	if (!createSwapchain(app, kQuadImageW + 2 * kQuadMarginX, kQuadImageH + 2 * kQuadMarginY, app.quadSwapchain))
		return false;

	return initActions(app);
}

// Tampons de profondeur des deux yeux (le décor est en 3D), anticrénelés si possible.
void createEyeDepth(App &app) {
	for (int eye = 0; eye < 2; eye++) {
		if (!app.eyeFbo[eye])
			glGenFramebuffers(1, &app.eyeFbo[eye]);
		if (app.eyeDepth[eye])
			glDeleteRenderbuffers(1, &app.eyeDepth[eye]);
		glGenRenderbuffers(1, &app.eyeDepth[eye]);
		glBindRenderbuffer(GL_RENDERBUFFER, app.eyeDepth[eye]);
		const Swapchain &sc = app.eyeSwapchains[eye];
		if (app.msaa > 1)
			app.renderbufferStorageMultisample(GL_RENDERBUFFER, app.msaa, GL_DEPTH_COMPONENT24, sc.width, sc.height);
		else
			glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, sc.width, sc.height);
		glBindRenderbuffer(GL_RENDERBUFFER, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, app.eyeFbo[eye]);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, app.eyeDepth[eye]);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void attachEyeColor(App &app, GLuint texture) {
	if (app.msaa > 1)
		app.framebufferTexture2DMultisample(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0, app.msaa);
	else
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
}

// Lie l'image d'un œil comme destination du rendu. Au premier passage, vérifie que
// l'anticrénelage est accepté par le casque ; sinon on s'en passe.
void bindEyeTarget(App &app, int eye, GLuint texture) {
	glBindFramebuffer(GL_FRAMEBUFFER, app.eyeFbo[eye]);
	attachEyeColor(app, texture);
	if (app.eyeTargetsChecked)
		return;
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE && app.msaa > 1) {
		LOGW("anticrénelage refusé : rendu sans anticrénelage");
		app.msaa = 1;
		createEyeDepth(app);
		glBindFramebuffer(GL_FRAMEBUFFER, app.eyeFbo[eye]);
		attachEyeColor(app, texture);
	}
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		LOGE("image de l'œil %d inutilisable (0x%x)", eye, glCheckFramebufferStatus(GL_FRAMEBUFFER));
	if (eye == 1)
		app.eyeTargetsChecked = true;
}

bool initGl(App &app) {
	glGenFramebuffers(1, &app.fbo);
	app.blitProgram = linkProgram(kBlitVs, kBlitFs);
	app.blitTexSize = glGetUniformLocation(app.blitProgram, "uTexSize");
	app.blitOutSize = glGetUniformLocation(app.blitProgram, "uOutSize");
	app.blitRect = glGetUniformLocation(app.blitProgram, "uRect");
	app.blitGamma = glGetUniformLocation(app.blitProgram, "uGamma");
	glGenTextures(1, &app.srcTex);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);

	const char *ext = (const char *)glGetString(GL_EXTENSIONS);
	if (ext && strstr(ext, "GL_EXT_multisampled_render_to_texture")) {
		app.renderbufferStorageMultisample = (RenderbufferStorageMultisampleFn)eglGetProcAddress("glRenderbufferStorageMultisampleEXT");
		app.framebufferTexture2DMultisample = (FramebufferTexture2DMultisampleFn)eglGetProcAddress("glFramebufferTexture2DMultisampleEXT");
		if (app.renderbufferStorageMultisample && app.framebufferTexture2DMultisample)
			app.msaa = 4;
	}
	LOGI("anticrénelage : x%d", app.msaa);
	createEyeDepth(app);

	app.sceneOk = app.scene.init(app.srgb);
	app.dungeonOk = app.dungeon.init(app.srgb);
	app.scene.setDungeon(&app.dungeon);
	app.ui.initGl(app.srgb);
	return app.sceneOk;
}

// Casque enlevé (le confort, « Pause casque retiré ») : le menu du jeu s'ouvre — le jeu est en pause,
// et il y reste quand on remet le casque. Là où il ne s'ouvre pas (une boutique, une scène, l'intro), ou
// s'il ne s'est pas ouvert, le jeu est figé jusqu'au retour du joueur.
bool sessionActive(const App &app) {
	return app.sessionState == XR_SESSION_STATE_VISIBLE || app.sessionState == XR_SESSION_STATE_FOCUSED;
}

void presenceFreeze(App &app, bool freeze) {
	if (freeze == app.presenceFroze)
		return;
	app.presenceFroze = freeze;
	CoreHost::get().setPaused(freeze || !sessionActive(app));
	LOGI("casque %s : jeu %s", freeze ? "enlevé" : "remis", freeze ? "figé" : "repris");
}

void presenceChanged(App &app, bool present, double now) {
	if (present == app.userPresent)
		return;
	app.userPresent = present;
	LOGI("présence de l'utilisateur : %s", present ? "là" : "partie");
	if (present) {
		app.presenceMenuWanted = false;
		presenceFreeze(app, false);
		return;
	}
	if (!app.comfort.presencePause)
		return;
	releaseAllKeys(app);
	lolvr::GameState gs;
	const bool menuOpen = CoreHost::get().gameState(gs) && gs.menuOpen;
	if (menuOpen)
		return; // (déjà en pause)
	if (app.gameStarted && (app.inDungeon || app.charSheet) && !app.level.sceneBusy && !app.chooserOpen) {
		// Le bouton des options du jeu, comme l'engrenage du poignet.
		app.synthU = 21.5f / 320.0f;
		app.synthV = 189.0f / 200.0f;
		app.synthClickUntil = now + 0.16;
		app.presenceMenuWanted = true;
		app.presenceSince = now;
	} else {
		presenceFreeze(app, true);
	}
}

void updatePresence(App &app, double now) {
	if (app.userPresent || !app.presenceMenuWanted)
		return;
	lolvr::GameState gs;
	if (CoreHost::get().gameState(gs) && gs.menuOpen) {
		app.presenceMenuWanted = false;
	} else if (now - app.presenceSince > 1.0) {
		// (le clic n'est pas passé : le casque ne dessine plus rien, ou le jeu était occupé)
		app.presenceMenuWanted = false;
		presenceFreeze(app, true);
	}
}

void pollXrEvents(App &app) {
	XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
	while (xrPollEvent(app.instance, &event) == XR_SUCCESS) {
		switch (event.type) {
		case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
			const XrEventDataSessionStateChanged *changed = (const XrEventDataSessionStateChanged *)&event;
			app.sessionState = changed->state;
			LOGI("état de la session : %d", (int)changed->state);
			switch (changed->state) {
			case XR_SESSION_STATE_READY: {
				XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
				begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
				if (XR_SUCCEEDED(xrBeginSession(app.session, &begin)))
					app.sessionRunning = true;
				break;
			}
			case XR_SESSION_STATE_STOPPING:
				xrEndSession(app.session);
				app.sessionRunning = false;
				break;
			case XR_SESSION_STATE_EXITING:
			case XR_SESSION_STATE_LOSS_PENDING:
				app.exitRequested = true;
				ANativeActivity_finish(app.androidApp->activity);
				break;
			default:
				break;
			}
			// Le jeu ne tourne que lorsque le casque est porté et l'application visible.
			bool active = changed->state == XR_SESSION_STATE_VISIBLE || changed->state == XR_SESSION_STATE_FOCUSED;
			CoreHost::get().setPaused(!active || app.presenceFroze);
			if (!active)
				Ambience::get().setMood(false, app.shownTheme);
			if (changed->state != XR_SESSION_STATE_FOCUSED)
				releaseAllKeys(app);
			break;
		}
#ifdef XR_EXT_user_presence
		case XR_TYPE_EVENT_DATA_USER_PRESENCE_CHANGED_EXT: {
			const XrEventDataUserPresenceChangedEXT *changed = (const XrEventDataUserPresenceChangedEXT *)&event;
			presenceChanged(app, changed->isUserPresent == XR_TRUE, nowSeconds());
			break;
		}
#endif
		case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
			app.exitRequested = true;
			ANativeActivity_finish(app.androidApp->activity);
			break;
		default:
			break;
		}
		event = XrEventDataBuffer{XR_TYPE_EVENT_DATA_BUFFER};
	}
}

void onAppCmd(android_app *androidApp, int32_t cmd) {
	App *app = (App *)androidApp->userData;
	if (cmd == APP_CMD_RESUME)
		app->resumed = true;
	else if (cmd == APP_CMD_PAUSE)
		app->resumed = false;
}

} // namespace lolvrapp
