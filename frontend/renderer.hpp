#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <map>
#include <string>

namespace gui {

struct Size { int width = 0, height = 0; };

class Renderer {
public:
    Renderer(SDL_Renderer* renderer, const std::string& assetDirectory, int textScale);
    ~Renderer();

    bool ready() const { return ready_; }
    const std::string& error() const { return error_; }
    void setTextScale(int percent);
    void setOffsetY(float offset) { offsetY_ = offset; }
    float offsetY() const { return offsetY_; }
    void rectangle(float x, float y, float w, float h, SDL_Color color, bool fill = true);
    void line(float x1, float y1, float x2, float y2, SDL_Color color);
    Size text(const std::string& value, float x, float y, int size, SDL_Color color, int maxWidth = 0);
    Size textClipped(const std::string& value, float x, float y, float w, float h, int size, SDL_Color color);
    Size measure(const std::string& value, int size, int maxWidth = 0);
    void texture(const std::string& name, float x, float y, float w, float h);
    void icon(int index, float x, float y, float size);
    SDL_Texture* load(const std::string& name, bool colorKey = false);
    bool screenshot(const std::string& path, std::string& error);

private:
    TTF_Font* font(int size);
    SDL_Texture* textTexture(const std::string& value, int size, SDL_Color color, int maxWidth, int& width, int& height);

    SDL_Renderer* renderer_;
    std::string assets_;
    int textScale_;
    float offsetY_ = 0;
    bool ready_ = false;
    std::string error_;
    std::map<int, TTF_Font*> fonts_;
    std::map<std::string, SDL_Texture*> textures_;
    std::map<std::string, SDL_Texture*> textTextures_;
};

SDL_Color rgb(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);

} // namespace gui
