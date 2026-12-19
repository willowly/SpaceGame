#pragma once

#include <interface/interface.hpp>
#include <actor/character.hpp>
#include "helper/rect.hpp"
#include "interface/font.hpp"
#include "helper/sprite.hpp"
#include "interface/text-widget.hpp"
#include "interface/item-slot-widget.hpp"

class InventoryWidget : public Widget {
    
    public:
        Sprite backgroundSprite;
        Color backgroundColor;
        float margin = 5;
        float spacing = 2;
        int columns = 8;

        ItemSlotWidget* itemSlot;

        TextWidget* tooltipTextTitle;

        void draw(DrawContext context,Rect rect,Character& user,IInventory& inventory,float weightOverride = -1,float maxWeightOverride = -1) {

            if(itemSlot == nullptr) {
                Debug::warn("item slot is null (inventory widget)");
            }

            Rect screen = context.getScreenSize();

            if(weightOverride < 0) {
                weightOverride = inventory.getTotalWeight();
            }

            if(maxWeightOverride < 0) {
                maxWeightOverride = inventory.maxWeight;
            }

            //interface.drawRect(vulkan,glm::vec2(0,-3),glm::vec2(101,12),glm::vec2(0.5,1),vec2(0.5,1),Color(0.5,0.5,0.5),solidTexture);
            
            Rect mainPanel = rect;
            context.drawRect(mainPanel,backgroundSprite,backgroundColor);
            
            ItemSlotInteractOptions interactOptions;
            
            if(maxWeightOverride == 0) {
                tooltipTextTitle->draw(context,mainPanel.topLeft() + vec2(margin),std::format("{:0}",weightOverride));
            } else {
                tooltipTextTitle->draw(context,mainPanel.topLeft() + vec2(margin),std::format("{:0}/{:0}",weightOverride,maxWeightOverride));
                interactOptions.spaceLeft = inventory.getSpaceLeft();
            }

            auto slotPosition = mainPanel.position;
            slotPosition += vec2(margin);
            slotPosition.y += tooltipTextTitle->height;
            slotPosition.y += margin;

            

            bool hoveringPanel = context.mouseInside(mainPanel);
            int column = 0;
            for (auto stackPtr : inventory.getItems())
            {
                if(stackPtr == nullptr) continue;

                if(itemSlot->draw(context,slotPosition,*stackPtr)) {
                    if(user.cursorStack.isEmpty()) {
                        user.itemSlotHoverActions(context,*stackPtr,interactOptions);
                        hoveringPanel = false;
                    }
                }

                slotPosition.x += (itemSlot->size.x + spacing);
                column++;
                if(column == columns) {
                    slotPosition.x = mainPanel.topLeft().x + margin;
                    slotPosition.y += (itemSlot->size.y + spacing);
                    column = 0;
                }
            }

            if(hoveringPanel) {
                ItemStack stack = user.cursorStack;
                user.inventoryHoverActions(context,inventory);
            }
            
            
        }

        string getTypeName() {
            return "inventory_widget";
        }
};