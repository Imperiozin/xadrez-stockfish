#pragma once
#include "Math3D.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

// Luzes locais usam unidades da cena; os ângulos do cone são dados em graus.
struct Light {
    enum class Type { Point, Spot };
    static constexpr std::size_t maxCount = 16; // Mesmo limite de scene.frag.

    Type type = Type::Point;
    Vec3 position{}, direction{0, -1, 0}, color{1, 1, 1};
    float intensity = 1, range = 10;
    float innerAngle = 20, outerAngle = 30;
    float flickerAmount = 0, flickerSpeed = 8, flickerPhase = 0;
    // A cena adota 20 unidades por metro: 0,1 unidade corresponde a 0,5 cm.
    static constexpr float unitsPerMeter = 20;
    bool candleAnimation = false, castsShadow = true;
    std::uint32_t seed = 0;
    float movementAmount = 0, movementSpeed = 1.4f;
    Vec3 colorMin{1, .52f, .16f}, colorMax{1, .58f, .20f};
    float shadowSoftness = 1, shadowSoftnessVariation = 0;
    // Estado da passagem de sombras, preenchido pelo renderizador, sem alterar a configuração.
    int shadowIndex = -1;
    Vec3 shadowPosition{};
    float shadowRange = 1;
    static constexpr float shadowNear = .02f;
    bool enabled = true;

    static Light point(Vec3 position, Vec3 color = {1, 1, 1},
                       float intensity = 10, float range = 12) {
        Light light;
        light.position = position;
        light.color = color;
        light.intensity = intensity;
        light.range = range;
        return light;
    }

    static Light spot(Vec3 position, Vec3 direction, Vec3 color = {1, 1, 1},
                      float intensity = 20, float range = 15,
                      float innerAngle = 15, float outerAngle = 25) {
        Light light = point(position, color, intensity, range);
        light.type = Type::Spot;
        light.direction = direction;
        light.innerAngle = innerAngle;
        light.outerAngle = outerAngle;
        return light;
    }

    static Light candle(Vec3 position, float intensity = 3, float range = 6) {
        Light light = point(position, {1, .55f, .18f}, intensity, range);
        light.flickerAmount = .07f;
        light.flickerSpeed = 1;
        light.movementAmount = .00005f * unitsPerMeter;
        light.candleAnimation = light.castsShadow = true;
        light.shadowSoftnessVariation = .08f;
        return light;
    }

    void validate() const {
        auto finite = [](Vec3 v) {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        };
        if ((type != Type::Point && type != Type::Spot) || !finite(position) || !finite(color) ||
            color.x < 0 || color.y < 0 || color.z < 0 ||
            !std::isfinite(intensity) || intensity < 0 || !std::isfinite(range) || range <= 0 ||
            !std::isfinite(flickerAmount) || flickerAmount < 0 || flickerAmount > 1 ||
            !std::isfinite(flickerSpeed) || flickerSpeed <= 0 || !std::isfinite(flickerPhase) ||
            !std::isfinite(movementAmount) || movementAmount < 0 ||
            !std::isfinite(movementSpeed) || movementSpeed <= 0 ||
            !finite(colorMin) || !finite(colorMax) ||
            colorMin.x < 0 || colorMin.y < 0 || colorMin.z < 0 ||
            colorMax.x < 0 || colorMax.y < 0 || colorMax.z < 0 ||
            !std::isfinite(shadowSoftness) || shadowSoftness < 0 ||
            !std::isfinite(shadowSoftnessVariation) || shadowSoftnessVariation < 0 ||
            shadowSoftnessVariation > 1 || (castsShadow && range <= shadowNear))
            throw std::runtime_error("Configuração de luz local inválida: verifique posição, tonalidades, intensidade, alcance, oscilação, deslocamento e suavidade");
        if (type == Type::Spot &&
            (!finite(direction) || !std::isfinite(dot(direction, direction)) ||
             dot(direction, direction) < 1e-12f ||
             !std::isfinite(innerAngle) || !std::isfinite(outerAngle) ||
             innerAngle < 0 || outerAngle <= innerAngle || outerAngle >= 90))
            throw std::runtime_error("Cone de luz inválido: use direção não nula e 0 <= ângulo interno < externo < 90 graus");
    }

    float smoothNoise(double time, std::uint32_t salt) const {
        // O hash depende da posição de repouso, nunca da posição animada.
        const float phase = flickerPhase + position.x * 1.37f + position.y * 2.11f + position.z * .73f;
        std::uint32_t phaseSeed;
        static_assert(sizeof(phaseSeed) == sizeof(phase));
        std::memcpy(&phaseSeed, &phase, sizeof(phaseSeed));
        auto random = [](std::uint32_t value) {
            value ^= value >> 16;
            value *= 0x7feb352du;
            value ^= value >> 15;
            value *= 0x846ca68bu;
            value ^= value >> 16;
            return 2.f * float(value & 0xffffffu) / float(0xffffffu) - 1.f;
        };
        // Perlin unidimensional: gradientes determinísticos e interpolação quíntica.
        // O deslocamento de fase impede que as velas atravessem juntas os nós do ruído.
        time += (1.0 + random(phaseSeed ^ seed ^ salt)) * 2048.0;
        const double interval = std::floor(time);
        const auto index = std::uint32_t(std::fmod(interval, 4294967296.0));
        const float fraction = float(time - interval);
        const float blend = fraction * fraction * fraction * (fraction * (fraction * 6 - 15) + 10);
        const float a = random(index ^ phaseSeed ^ seed ^ salt) * fraction;
        const float b = random((index + 1u) ^ phaseSeed ^ seed ^ salt) * (fraction - 1);
        return std::clamp(2 * (a + (b - a) * blend), -1.f, 1.f);
    }

    float flickerWave(double seconds) const {
        if (!std::isfinite(seconds))
            throw std::runtime_error("Tempo inválido para a oscilação da luz");
        const double t = std::fmod(std::max(0.0, seconds), 4294967296.0) * flickerSpeed;
        return std::clamp(.7f * smoothNoise(t * .45, 0x9e3779b9u) +
                          .3f * smoothNoise(t * 1.7, 0x85ebca6bu), -1.f, 1.f);
    }

    float flickerMultiplier(double seconds) const {
        return flickerAmount == 0 ? 1 : 1 + flickerAmount * flickerWave(seconds);
    }

    // A transformação afeta posição e direção; o alcance permanece em unidades do mundo.
    Light sample(double seconds, const Mat4 &parent = Mat4::identity()) const {
        validate();
        Light frame = *this;
        frame.position = transformPoint(parent, position);
        if (type == Type::Spot) {
            frame.direction = transformDirection(parent, direction);
            frame.validate();
            frame.direction = normalized(frame.direction);
        }
        const float wave = (flickerAmount > 0 || candleAnimation) ? flickerWave(seconds) : 0;
        frame.intensity *= 1 + flickerAmount * wave;
        if (candleAnimation) {
            // Cor e energia compartilham a mesma amostra; mais energia aproxima a luz do amarelo.
            frame.color = colorMin + (colorMax - colorMin) * (.5f + .5f * wave);
            const double t = std::fmod(std::max(0.0, seconds), 4294967296.0) * movementSpeed;
            // Limite esférico conservador, com menos deslocamento vertical; em unidades do mundo.
            frame.position = frame.position + Vec3{smoothNoise(t, 0x68bc21ebu),
                .5f * smoothNoise(t * .83, 0x02e5be93u),
                smoothNoise(t * 1.13, 0x967a889bu)} * (movementAmount / 1.5f);
            frame.shadowSoftness *= 1 + shadowSoftnessVariation *
                (.7f * smoothNoise(t * .61, 0xb5297a4du) + .3f * wave);
        }
        frame.validate();
        return frame;
    }
};
