#pragma once
#include <functional>

#include "canvas.h"

using Draw = std::function<void(Canvas &)>;

// Kompletter Bildaufbau in 8 Graustufen, danach schnelle partielle Updates in
// Schwarzweiß für den beweglichen Teil.
//
// Die Inkplate-Bibliothek erlaubt partielle Updates nur im 1-Bit-Modus. Nach
// dem Graustufenbild merken wir uns deshalb den beweglichen Teil als
// 1-Bit-Bild. Ein partielles Update steuert nur Pixel an, die sich dagegen
// ändern; die Graustufen daneben bleiben unberührt. Bedingung: Beweglicher und
// fester Teil dürfen sich nicht überlappen.
class Panel : public Canvas {
  public:
    void begin();
    void pixel(int x, int y, uint8_t gray) override;
    void full(const Draw &fixed, const Draw &moving = nullptr);
    void partial(const Draw &moving);

  private:
    void drawMoving(const Draw &moving);
};
