// lol-vr-3d — model_image.cpp (voir model3d.h) : les images d'un modèle. Le casque donne les siennes en KTX2 (Basis
// Universal), que la bibliothèque du même nom décode ; ailleurs, du PNG ou du JPEG (stb_image, compilée dans decor.cpp).
#include "model3d.h"

#include <cstring>

#include "basisu_transcoder.h"
#include "third_party/stb_image.h"

namespace lolvr {

bool decodeModelImage(Model3D::Image &img, int maxSide, std::string &why) {
	static const uint8_t kKtx2[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};
	const uint32_t kMost = 4096;
	if (img.file.size() < 16 || img.file.size() > (64u << 20)) {
		why = "image absente ou démesurée";
		return false;
	}
	if (memcmp(img.file.data(), kKtx2, 12)) {
		int w = 0, h = 0, n = 0;
		if (!stbi_info_from_memory(img.file.data(), (int)img.file.size(), &w, &h, &n) || w < 1 || h < 1 || w > (int)kMost || h > (int)kMost) {
			why = "image d'une sorte inconnue";
			return false;
		}
		uint8_t *px = stbi_load_from_memory(img.file.data(), (int)img.file.size(), &w, &h, &n, 4);
		if (!px) {
			why = "image illisible";
			return false;
		}
		img.w = w;
		img.h = h;
		img.rgba.assign(px, px + (size_t)w * h * 4);
		stbi_image_free(px);
		return true;
	}
	static const bool ready = (basist::basisu_transcoder_init(), true);
	(void)ready;
	basist::ktx2_transcoder t;
	if (!t.init(img.file.data(), (uint32_t)img.file.size()) || t.get_width() > kMost || t.get_height() > kMost || !t.start_transcoding()) {
		why = "image KTX2 illisible";
		return false;
	}
	uint32_t level = 0;
	basist::ktx2_image_level_info info;
	while (level + 1 < t.get_levels() && t.get_image_level_info(info, level, 0, 0) && (int)(info.m_orig_width > info.m_orig_height ? info.m_orig_width : info.m_orig_height) > maxSide)
		level++;
	if (!t.get_image_level_info(info, level, 0, 0) || !info.m_orig_width || !info.m_orig_height) {
		why = "image KTX2 sans taille";
		return false;
	}
	const uint32_t w = info.m_orig_width, h = info.m_orig_height;
	img.rgba.resize((size_t)w * h * 4);
	if (!t.transcode_image_level(level, 0, 0, img.rgba.data(), w * h, basist::transcoder_texture_format::cTFRGBA32, 0, w, h)) {
		img.rgba.clear();
		why = "image KTX2 non décodée";
		return false;
	}
	img.w = (int)w;
	img.h = (int)h;
	return true;
}

} // namespace lolvr
