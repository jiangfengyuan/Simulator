#include "renderer.hpp"

#include <algorithm>
#include <sstream>

namespace gui {

SDL_Color rgb(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    SDL_Color color = {r, g, b, a};
    return color;
}

Renderer::Renderer(SDL_Renderer* renderer, const std::string& assetDirectory, int textScale)
    : renderer_(renderer), assets_(assetDirectory), textScale_(textScale) {
    if (!TTF_Init()) {
        error_ = std::string("SDL_ttf 初始化失败：") + SDL_GetError();
        return;
    }
    if (!font(18)) return;
    const char* required[] = {"industry-atlas.bmp", "office-startup.bmp", "office-group.bmp", "retail-stockroom.bmp", "manufacturing-workshop.bmp", "software-project.bmp"};
    for (const char* name : required) {
        if (!load(name, std::string(name) == "industry-atlas.bmp")) {
            ready_ = false;
            return;
        }
    }
    ready_ = true;
}

Renderer::~Renderer() {
    for (auto& item : textTextures_) SDL_DestroyTexture(item.second);
    for (auto& item : textures_) SDL_DestroyTexture(item.second);
    for (auto& item : fonts_) TTF_CloseFont(item.second);
    TTF_Quit();
}

void Renderer::setTextScale(int percent) {
    textScale_ = std::max(100, std::min(200, percent));
}

TTF_Font* Renderer::font(int size) {
    const int scaled = std::max(10, size * textScale_ / 100);
    auto found = fonts_.find(scaled);
    if (found != fonts_.end()) return found->second;
    TTF_Font* loaded = TTF_OpenFont((assets_ + "/NotoSansCJKsc-Regular.otf").c_str(), static_cast<float>(scaled));
    if (!loaded) {
        error_ = "无法加载本地中文字体 " + assets_ + "/NotoSansCJKsc-Regular.otf：" + SDL_GetError();
        return nullptr;
    }
    fonts_[scaled] = loaded;
    return loaded;
}

SDL_Texture* Renderer::load(const std::string& name, bool colorKey) {
    auto found = textures_.find(name);
    if (found != textures_.end()) return found->second;
    SDL_Surface* surface = SDL_LoadBMP((assets_ + "/" + name).c_str());
    if (!surface) {
        error_ = "无法打开纹理 " + assets_ + "/" + name + "：" + SDL_GetError();
        return nullptr;
    }
    if (colorKey) SDL_SetSurfaceColorKey(surface, true, SDL_MapRGB(SDL_GetPixelFormatDetails(surface->format), nullptr, 255, 0, 255));
    SDL_Texture* result = SDL_CreateTextureFromSurface(renderer_, surface);
    SDL_DestroySurface(surface);
    if (!result) {
        error_ = std::string("无法创建纹理：") + SDL_GetError();
        return nullptr;
    }
    SDL_SetTextureBlendMode(result, SDL_BLENDMODE_BLEND);
    textures_[name] = result;
    return result;
}

SDL_Texture* Renderer::textTexture(const std::string& value, int size, SDL_Color color, int maxWidth, int& width, int& height) {
    std::ostringstream key;
    key << size << ':' << textScale_ << ':' << maxWidth << ':' << static_cast<int>(color.r) << ':' << static_cast<int>(color.g) << ':'
        << static_cast<int>(color.b) << ':' << value;
    auto found = textTextures_.find(key.str());
    if (found != textTextures_.end()) {
        float w = 0, h = 0;
        SDL_GetTextureSize(found->second, &w, &h);
        width = static_cast<int>(w);
        height = static_cast<int>(h);
        return found->second;
    }
    TTF_Font* face = font(size);
    if (!face) return nullptr;
    SDL_Surface* surface = maxWidth > 0
        ? TTF_RenderText_Blended_Wrapped(face, value.c_str(), value.size(), color, maxWidth)
        : TTF_RenderText_Blended(face, value.c_str(), value.size(), color);
    if (!surface) {
        error_ = std::string("文字渲染失败：") + SDL_GetError();
        return nullptr;
    }
    SDL_Texture* result = SDL_CreateTextureFromSurface(renderer_, surface);
    width = surface->w;
    height = surface->h;
    SDL_DestroySurface(surface);
    if (!result) return nullptr;
    if (textTextures_.size() > 512) {
        auto oldest = textTextures_.begin();
        SDL_DestroyTexture(oldest->second);
        textTextures_.erase(oldest);
    }
    textTextures_[key.str()] = result;
    return result;
}

Size Renderer::measure(const std::string& value, int size, int maxWidth) {
    int width = 0, height = 0;
    textTexture(value, size, rgb(0, 0, 0), maxWidth, width, height);
    return {width, height};
}

Size Renderer::text(const std::string& value, float x, float y, int size, SDL_Color color, int maxWidth) {
    int width = 0, height = 0;
    SDL_Texture* texture = textTexture(value.empty() ? " " : value, size, color, maxWidth, width, height);
    if (!texture) return {};
    SDL_FRect target = {x, y + offsetY_, static_cast<float>(width), static_cast<float>(height)};
    SDL_RenderTexture(renderer_, texture, nullptr, &target);
    return {width, height};
}

Size Renderer::textClipped(const std::string& value, float x, float y, float w, float h, int size, SDL_Color color) {
    SDL_Rect previous = {0, 0, 0, 0};
    SDL_GetRenderClipRect(renderer_, &previous);
    const bool hadClip = SDL_RenderClipEnabled(renderer_);
    SDL_Rect clip = {static_cast<int>(x), static_cast<int>(y + offsetY_), static_cast<int>(w), static_cast<int>(h)};
    if (hadClip) {
        const int left = std::max(clip.x, previous.x);
        const int top = std::max(clip.y, previous.y);
        const int right = std::min(clip.x + clip.w, previous.x + previous.w);
        const int bottom = std::min(clip.y + clip.h, previous.y + previous.h);
        clip = {left, top, std::max(0, right - left), std::max(0, bottom - top)};
    }
    SDL_SetRenderClipRect(renderer_, &clip);
    const Size result = text(value, x, y, size, color);
    SDL_SetRenderClipRect(renderer_, hadClip ? &previous : nullptr);
    return result;
}

void Renderer::rectangle(float x, float y, float w, float h, SDL_Color color, bool fill) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_FRect rect = {x, y + offsetY_, w, h};
    if (fill) SDL_RenderFillRect(renderer_, &rect);
    else SDL_RenderRect(renderer_, &rect);
}

void Renderer::line(float x1, float y1, float x2, float y2, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderLine(renderer_, x1, y1 + offsetY_, x2, y2 + offsetY_);
}

void Renderer::texture(const std::string& name, float x, float y, float w, float h) {
    SDL_Texture* texture = load(name);
    if (!texture) return;
    SDL_FRect target = {x, y + offsetY_, w, h};
    SDL_RenderTexture(renderer_, texture, nullptr, &target);
}

void Renderer::icon(int index, float x, float y, float size) {
    if (index < 0 || index >= 22) return;
    SDL_Texture* texture = load("industry-atlas.bmp", true);
    if (!texture) return;
    SDL_FRect source = {static_cast<float>((index % 11) * 64), static_cast<float>((index / 11) * 64), 64, 64};
    SDL_FRect target = {x, y + offsetY_, size, size};
    SDL_RenderTexture(renderer_, texture, &source, &target);
}

bool Renderer::screenshot(const std::string& path, std::string& error) {
    SDL_Surface* surface = SDL_RenderReadPixels(renderer_, nullptr);
    if (!surface) {
        error = SDL_GetError();
        return false;
    }
    const bool saved = SDL_SaveBMP(surface, path.c_str());
    if (!saved) error = SDL_GetError();
    SDL_DestroySurface(surface);
    return saved;
}

} // namespace gui
