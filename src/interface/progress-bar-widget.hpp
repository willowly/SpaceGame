#pragma once
#include <glm/glm.hpp>
#include "helper/sprite.hpp"
#include "graphics/color.hpp"
#include "interface/interface.hpp"
#include "widget.hpp"

using glm::vec2;

struct ProgressBarWidget : public Widget {
    
    vec2 position;
    vec2 size;
    vec2 anchor;
    vec2 pivot;
    Sprite sprite;
    Color color;
    Sprite backgroundSprite;
    Color backgroundColor;

    Rect getRect(Rect parent) {
        return Rect::anchored(Rect::withPivot(position,size,pivot),parent,anchor);
    }

    Rect draw(DrawContext context,float progress) {
        return draw(context,context.getScreenSize(),progress);
    }

    Rect draw(DrawContext context,Rect parent,float progress) {
        auto barRect = getRect(parent);
        context.drawRect(barRect,backgroundSprite,backgroundColor); //background
        progress = fmin(fmax(progress,0),1);
        auto barRectFront = Rect::anchored(Rect::withPivot(vec2(barRect.size.x*progress,barRect.size.y),vec2(0,0.5)),barRect,vec2(0,0.5));
        context.drawRect(barRectFront,sprite,color); //foreground
        return barRect;
    }

    string getTypeName() override {
        return "progress_bar_widget";
    }
};