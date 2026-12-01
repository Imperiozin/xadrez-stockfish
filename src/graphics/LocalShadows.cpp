#include "LocalShadows.h"
#include <stdexcept>

namespace {
// Convenção de faces de cubemap: +X, -X, +Y, -Y, +Z, -Z.
Mat4 faceProjection(Vec3 position, float range, int face) {
    static const Vec3 forwards[] = {{1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}};
    static const Vec3 ups[] = {{0,-1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}, {0,-1,0}, {0,-1,0}};
    const auto f = forwards[face], s = cross(f, ups[face]), u = cross(s, f);
    auto view = Mat4::identity();
    view.v[0] = s.x; view.v[4] = s.y; view.v[8] = s.z;
    view.v[1] = u.x; view.v[5] = u.y; view.v[9] = u.z;
    view.v[2] = -f.x; view.v[6] = -f.y; view.v[10] = -f.z;
    view.v[12] = -dot(s, position); view.v[13] = -dot(u, position); view.v[14] = dot(f, position);
    Mat4 projection;
    projection.v[0] = projection.v[5] = 1; // Campo de visão de 90°.
    projection.v[10] = -(range + Light::shadowNear) / (range - Light::shadowNear);
    projection.v[11] = -1;
    projection.v[14] = -2 * range * Light::shadowNear / (range - Light::shadowNear);
    return projection * view;
}
}

LocalShadows::~LocalShadows() {
    if (texture) glDeleteTextures(1, &texture);
    if (framebuffer) glDeleteFramebuffers(1, &framebuffer);
    if (staticTexture) glDeleteTextures(1, &staticTexture);
    if (staticFramebuffer) glDeleteFramebuffers(1, &staticFramebuffer);
}

void LocalShadows::allocate(std::size_t lights, bool withStaticCache) {
    if (!depthShader) depthShader = std::make_unique<Shader>("shadow.vert", "shadow.frag", "local_shadow.geom");
    if (!texture) glGenTextures(1, &texture);
    if (!framebuffer) glGenFramebuffers(1, &framebuffer);
    if (withStaticCache && !staticTexture) {
        glGenTextures(1, &staticTexture);
        glGenFramebuffers(1, &staticFramebuffer);
    }
    glActiveTexture(GL_TEXTURE5);
    auto storage = [&](GLuint map, GLuint target) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, map);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, resolution, resolution,
                     static_cast<GLsizei>(lights * 6), 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, map, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Falha ao criar o mapa de sombras das velas");
    };
    storage(texture, framebuffer);
    if (withStaticCache) storage(staticTexture, staticFramebuffer);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    count = lights;
    cacheStatic = withStaticCache;
    snapshots.resize(lights);
    lastUpdate = -1;
}

void LocalShadows::update(std::vector<Light> &lights, double seconds,
                          const std::function<void(Shader &)> &drawScene) {
    // Sem revisões de geometria, considere a cena dinâmica a cada instante distinto.
    const std::string frame(reinterpret_cast<const char *>(&seconds), sizeof(seconds));
    update(lights, seconds, {}, frame, {}, drawScene);
}

void LocalShadows::update(std::vector<Light> &lights, double seconds,
                          const std::string &staticGeometry, const std::string &dynamicGeometry,
                          const std::function<void(Shader &)> &drawStatic,
                          const std::function<void(Shader &)> &drawDynamic) {
    if (!std::isfinite(seconds)) throw std::runtime_error("Tempo inválido para as sombras locais");
    const auto active = std::count_if(lights.begin(), lights.end(), [](const Light &light) { return light.enabled; });
    if (active > static_cast<std::ptrdiff_t>(Light::maxCount))
        throw std::runtime_error("Limite de 16 luzes locais ativas excedido na cena");
    std::vector<Light *> sources;
    for (auto &light : lights) {
        light.shadowIndex = -1;
        if (!light.enabled) continue;
        light.validate();
        if (light.castsShadow) sources.push_back(&light);
    }
    if (sources.empty()) {
        lastUpdate = -1;
        return;
    }
    if (sources.size() != count || cacheStatic != bool(drawStatic)) allocate(sources.size(), bool(drawStatic));
    const bool reset = lastUpdate < 0 || seconds < lastUpdate;
    std::vector<bool> dirty(count), staticDirty(count);
    bool anyDirty = false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto delta = sources[i]->position - snapshots[i].position;
        const bool sourceChanged = reset || dot(delta, delta) != 0 || sources[i]->range != snapshots[i].range;
        staticDirty[i] = sourceChanged || staticGeometry != staticState;
        dirty[i] = staticDirty[i] || dynamicGeometry != dynamicState;
        anyDirty = anyDirty || dirty[i];
    }
    // Intensidade, cor e PCF não invalidam a profundidade; geometria e posição respeitam 30 Hz.
    const bool refresh = anyDirty && (reset || seconds - lastUpdate >= 1 / updatesPerSecond);
    if (refresh) {
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0); // Evita leitura e escrita simultâneas da textura.
        glActiveTexture(GL_TEXTURE0);
        glViewport(0, 0, resolution, resolution);
    }
    auto layered = [](GLuint target, GLuint map) {
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, map, 0);
    };
    auto clearSource = [](GLuint target, GLuint map, std::size_t index) {
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        for (int face = 0; face < 6; ++face) {
            glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, map, 0,
                                      static_cast<GLint>(index * 6 + face));
            glClear(GL_DEPTH_BUFFER_BIT);
        }
    };
    for (std::size_t index = 0; index < count; ++index) {
        auto &light = *sources[index];
        if (refresh && dirty[index]) {
            snapshots[index] = {light.position, light.range};
            std::array<Mat4, 6> faces;
            for (int face = 0; face < 6; ++face)
                faces[face] = faceProjection(light.position, light.range, face);
            // O geometry shader distribui uma única submissão da cena entre as seis faces.
            depthShader->use(Mat4::identity(), light.position);
            depthShader->pointShadowFaces(faces, static_cast<int>(index * 6));
            if (cacheStatic) {
                if (staticDirty[index]) {
                    clearSource(staticFramebuffer, staticTexture, index);
                    layered(staticFramebuffer, staticTexture);
                    drawStatic(*depthShader);
                }
                // Copia a base estática de cada face sem redesenhar seus modelos.
                for (int face = 0; face < 6; ++face) {
                    const auto layer = static_cast<GLint>(index * 6 + face);
                    glBindFramebuffer(GL_READ_FRAMEBUFFER, staticFramebuffer);
                    glFramebufferTextureLayer(GL_READ_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, staticTexture, 0, layer);
                    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
                    glFramebufferTextureLayer(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, texture, 0, layer);
                    glBlitFramebuffer(0, 0, resolution, resolution, 0, 0, resolution, resolution,
                                      GL_DEPTH_BUFFER_BIT, GL_NEAREST);
                }
            } else {
                clearSource(framebuffer, texture, index);
            }
            layered(framebuffer, texture);
            if (drawDynamic) drawDynamic(*depthShader);
        }
        light.shadowIndex = static_cast<int>(index);
        // A consulta usa a posição exata que gerou o mapa, mesmo entre atualizações.
        light.shadowPosition = snapshots[index].position;
        light.shadowRange = snapshots[index].range;
    }
    if (refresh) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        lastUpdate = seconds;
        staticState = staticGeometry;
        dynamicState = dynamicGeometry;
    }
}
