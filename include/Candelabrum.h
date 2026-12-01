#pragma once
#include "Object.h"

class Candelabrum : public Object {
    struct Impl;
    std::unique_ptr<Impl> impl;
    int selectedSize = 0;

  public:
    explicit Candelabrum(int size = 0);
    ~Candelabrum() override;
    int size() const { return selectedSize; }
    void setSize(int size);
    Vec3 gripPosition() const;
    void draw(Shader &shader, const Mat4 &parent) override;
    void drawTransparent(Shader &shader, const Mat4 &parent) override;
    void collectLights(std::vector<Light> &result, const Mat4 &parent, double seconds) const override;
};
