#pragma once
#include "Shader.h"
#include <functional>
#include <memory>

// Seis camadas por luz pontual, compartilhando um único sampler OpenGL 3.3.
class LocalShadows {
    GLuint texture = 0, framebuffer = 0;
    GLuint staticTexture = 0, staticFramebuffer = 0;
    std::size_t count = 0;
    double lastUpdate = -1;
    bool cacheStatic = false;
    std::string staticState, dynamicState;
    struct Snapshot { Vec3 position; float range; };
    std::vector<Snapshot> snapshots;
    std::unique_ptr<Shader> depthShader;
    void allocate(std::size_t lights, bool withStaticCache);

  public:
    static constexpr int resolution = 512;
    static constexpr double updatesPerSecond = 30;
    ~LocalShadows();
    LocalShadows() = default;
    LocalShadows(const LocalShadows &) = delete;
    LocalShadows &operator=(const LocalShadows &) = delete;
    void update(std::vector<Light> &lights, double seconds,
                const std::function<void(Shader &)> &drawScene);
    void update(std::vector<Light> &lights, double seconds,
                const std::string &staticGeometry, const std::string &dynamicGeometry,
                const std::function<void(Shader &)> &drawStatic,
                const std::function<void(Shader &)> &drawDynamic);
    GLuint depthTexture() const { return texture; }
};
