#include "Candelabrum.h"
#include "stockfish.hpp"
#include "../../vendor/stb_image.h"
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <cfloat>
#include <map>
#include <numeric>
#include <random>
#include <stdexcept>

namespace {
struct Bounds {
    Vec3 low{FLT_MAX, FLT_MAX, FLT_MAX}, high{-FLT_MAX, -FLT_MAX, -FLT_MAX};
    void add(Vec3 p) {
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
};

// Cada chama usa planos cruzados. Agrupa os planos pelo centro para obter uma fonte por pavio.
std::vector<Vec3> flameCenters(const aiMesh &mesh, Vec3 origin, float factor, float mergeDistance) {
    std::vector<unsigned> roots(mesh.mNumVertices);
    std::iota(roots.begin(), roots.end(), 0);
    auto root = [&](unsigned i) {
        while (roots[i] != i) i = roots[i] = roots[roots[i]];
        return i;
    };
    for (unsigned f = 0; f < mesh.mNumFaces; ++f) {
        const auto &face = mesh.mFaces[f];
        for (unsigned i = 1; i < face.mNumIndices; ++i)
            roots[root(face.mIndices[i])] = root(face.mIndices[0]);
    }
    std::map<unsigned, Bounds> groups;
    for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
        const auto p = mesh.mVertices[i];
        groups[root(i)].add((Vec3{p.x, p.y, p.z} - origin) * factor);
    }
    std::vector<Vec3> centers;
    for (const auto &group : groups) {
        const auto center = (group.second.low + group.second.high) * .5f;
        if (std::none_of(centers.begin(), centers.end(), [&](Vec3 previous) {
            const auto offset = center - previous;
            return dot(offset, offset) < mergeDistance * mergeDistance;
        })) centers.push_back(center);
    }
    return centers;
}

GLuint loadTexture(const arquivos::path &path) {
    int width, height, channels;
    stbi_set_flip_vertically_on_load(false);
    auto *pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
    if (!pixels) throw std::runtime_error("Falha ao carregar textura do candelabro: " + path.string());
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}
}

struct Candelabrum::Impl {
    struct Part {
        std::unique_ptr<Mesh> mesh;
        bool flame;
        std::size_t lightIndex = 0;
        Vec3 tint{1, 1, 1};
        float brightness = 1;
        GLuint texture = 0;
    };
    std::vector<Part> parts;
    std::map<std::string, GLuint> textures;
    int size = 3;
    float height = 4.2f;
    ~Impl() {
        for (const auto &texture : textures) glDeleteTextures(1, &texture.second);
    }
};

Candelabrum::Candelabrum(int size) : impl(std::make_unique<Impl>()), selectedSize(size) {
    if (size < 0 || size > 3)
        throw std::runtime_error("Tamanho inválido para o candelabro");
    // O tamanho zero mantém o modelo grande disponível para habilitar depois.
    impl->size = size == 0 ? 3 : size;
    const char *models[] = {"", "menor", "medio", "maior"};
    const float heights[] = {0, 2.1f, 3.15f, 4.2f};
    const float height = impl->height = heights[impl->size];
    const auto folder = pastaDoExecutavel() / "assets/objects/candelabrum";
    Assimp::Importer importer;
    importer.SetPropertyBool(AI_CONFIG_PP_PTV_KEEP_HIERARCHY, true);
    const auto filename = std::string("candelabro_") + models[impl->size] + "_4k.fbx";
    const auto *scene = importer.ReadFile((folder / filename).string(),
        aiProcess_Triangulate | aiProcess_PreTransformVertices | aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices | aiProcess_ValidateDataStructure | aiProcess_FlipUVs);
    if (!scene || !scene->HasMeshes() || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
        throw std::runtime_error("Falha ao importar o candelabro: " + std::string(importer.GetErrorString()));
    Bounds bounds;
    for (unsigned i = 0; i < scene->mNumMeshes; ++i) {
        const auto &mesh = *scene->mMeshes[i];
        if (!mesh.HasNormals() || !mesh.HasTextureCoords(0))
            throw std::runtime_error("Candelabro sem normais ou coordenadas de textura");
        for (unsigned j = 0; j < mesh.mNumVertices; ++j) {
            const auto p = mesh.mVertices[j];
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
                throw std::runtime_error("Coordenadas inválidas no candelabro");
            bounds.add({p.x, p.y, p.z});
        }
    }
    if (bounds.high.y <= bounds.low.y)
        throw std::runtime_error("Candelabro sem geometria válida");
    const float factor = height / (bounds.high.y - bounds.low.y);
    const Vec3 origin{(bounds.low.x + bounds.high.x) * .5f, bounds.low.y,
                      (bounds.low.z + bounds.high.z) * .5f};
    std::mt19937 random(std::random_device{}());
    std::uniform_real_distribution<float> speed(2, 3.5f);
    for (unsigned i = 0; i < scene->mNumMeshes; ++i) {
        const auto &mesh = *scene->mMeshes[i];
        aiString material;
        scene->mMaterials[mesh.mMaterialIndex]->Get(AI_MATKEY_NAME, material);
        const bool flame = std::string(material.C_Str()).find("flame") != std::string::npos;
        // Cada modelo possui seu próprio latão; o médio também separa a cera.
        const auto textureName = std::string(material.C_Str()) + "_diff_4k.png";
        auto texture = impl->textures.find(textureName);
        if (texture == impl->textures.end())
            texture = impl->textures.emplace(textureName, loadTexture(folder / "textures" / textureName)).first;
        const auto centers = flame ? flameCenters(mesh, origin, factor, height * .02f) : std::vector<Vec3>{};
        if (flame && centers.empty()) continue;
        const auto firstLight = lights.size();
        for (const auto center : centers) {
            auto light = Light::candle(center, 6.f, 14.f);
            light.seed = static_cast<std::uint32_t>(random());
            light.flickerSpeed = speed(random);
            lights.push_back(light);
        }
        // Uma malha por pavio permite variar o brilho e a cor sem deslocar a base da chama.
        std::vector<std::vector<Vertex>> batches(flame ? centers.size() : 1);
        for (unsigned f = 0; f < mesh.mNumFaces; ++f) {
            const auto &face = mesh.mFaces[f];
            if (face.mNumIndices != 3) continue;
            std::size_t batch = 0;
            if (flame) {
                Vec3 center{};
                for (unsigned j = 0; j < 3; ++j) {
                    const auto p = mesh.mVertices[face.mIndices[j]];
                    center = center + (Vec3{p.x, p.y, p.z} - origin) * (factor / 3);
                }
                float nearest = FLT_MAX;
                for (std::size_t c = 0; c < centers.size(); ++c) {
                    const auto delta = center - centers[c];
                    if (dot(delta, delta) < nearest) { nearest = dot(delta, delta); batch = c; }
                }
            }
            for (unsigned j = 0; j < 3; ++j) {
                const unsigned index = face.mIndices[j];
                const auto p = mesh.mVertices[index], n = mesh.mNormals[index];
                const auto uv = mesh.mTextureCoords[0][index];
                batches[batch].push_back({(Vec3{p.x, p.y, p.z} - origin) * factor,
                                    {n.x, n.y, n.z}, {uv.x, uv.y}});
            }
        }
        for (std::size_t b = 0; b < batches.size(); ++b)
            impl->parts.push_back({std::make_unique<Mesh>(batches[b]), flame, firstLight + b,
                                   {1, 1, 1}, 1, texture->second});
    }
    if (lights.empty() || lights.size() > Light::maxCount)
        throw std::runtime_error("Não foi possível identificar as chamas do candelabro");
}

Candelabrum::~Candelabrum() = default;

void Candelabrum::setSize(int size) {
    if (size < 0 || size > 3)
        throw std::runtime_error("Tamanho inválido para o candelabro");
    if (size != 0 && size != impl->size) {
        // Só substitui os recursos após o novo modelo carregar por completo.
        Candelabrum replacement(size);
        impl.swap(replacement.impl);
        lights.swap(replacement.lights);
    }
    selectedSize = size;
}

Vec3 Candelabrum::gripPosition() const {
    return {0, impl->height * (1.35f / 4.2f), 0};
}

void Candelabrum::collectLights(std::vector<Light> &result, const Mat4 &parent, double seconds) const {
    if (selectedSize == 0) return;
    const auto world = model(parent);
    for (std::size_t i = 0; i < lights.size(); ++i) {
        const auto &base = lights[i];
        if (!base.enabled) {
            for (auto &part : impl->parts)
                if (part.flame && part.lightIndex == i) part.brightness = 0;
            continue;
        }
        const auto sampled = base.sample(seconds, world);
        result.push_back(sampled);
        for (auto &part : impl->parts) {
            if (!part.flame || part.lightIndex != i) continue;
            part.brightness = base.intensity > 0 ? sampled.intensity / base.intensity : 0;
            const auto middle = base.candleAnimation ? (base.colorMin + base.colorMax) * .5f : base.color;
            part.tint = {sampled.color.x / std::max(.001f, middle.x),
                         sampled.color.y / std::max(.001f, middle.y),
                         sampled.color.z / std::max(.001f, middle.z)};
        }
    }
}

void Candelabrum::draw(Shader &shader, const Mat4 &parent) {
    if (selectedSize == 0) return;
    const auto world = model(parent);
    for (const auto &part : impl->parts) {
        if (part.flame) continue;
        shader.object(world, {1, 1, 1});
        shader.modelTexture(part.texture);
        part.mesh->draw();
    }
}

void Candelabrum::drawTransparent(Shader &shader, const Mat4 &parent) {
    if (selectedSize == 0) return;
    const auto world = model(parent);
    // A emissão texturizada só existe na passagem de cor; as chamas não lançam sombras.
    if (!shader.emission({1, 1, 1}, true)) return;
    GLboolean depthMask;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
    const bool blending = glIsEnabled(GL_BLEND) == GL_TRUE;
    GLint sourceRgb, destinationRgb, sourceAlpha, destinationAlpha, equationRgb, equationAlpha;
    glGetIntegerv(GL_BLEND_SRC_RGB, &sourceRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &destinationRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &sourceAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &destinationAlpha);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &equationRgb);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equationAlpha);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    for (const auto &part : impl->parts) {
        if (!part.flame || part.brightness <= 0) continue;
        // A geometria permanece presa ao pavio; somente a fonte luminosa oscila na posição.
        shader.object(world, {1, 1, 1});
        shader.emission(part.tint * (2.5f * part.brightness), true);
        shader.modelTexture(part.texture);
        part.mesh->draw();
    }
    glDepthMask(depthMask);
    glBlendEquationSeparate(equationRgb, equationAlpha);
    glBlendFuncSeparate(sourceRgb, destinationRgb, sourceAlpha, destinationAlpha);
    if (!blending) glDisable(GL_BLEND);
    shader.emission({});
}
