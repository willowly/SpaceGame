#pragma once
#include "type-info.hpp"
#include "interface/widgets-all.hpp"

#define WIDGET_TYPE(widgetClass,name) \
    TypeInfo* name = registry.addTypeInfo<widgetClass>(#name); \
    name->setParent(widget);

namespace TypeInfoLoader {

    inline void loadWidget(Registry& registry) {

        auto widget = registry.addTypeInfo<Widget>("widget");
        
        TypeInfo* inventoryWidget = registry.addTypeInfo<InventoryWidget>("inventory_widget");
        //inventoryWidget->parent = widget;
        inventoryWidget->constructorFunction = [&]() { return std::make_unique<InventoryWidget>(); };
        inventoryWidget->addConstProperty("background_sprite",&InventoryWidget::backgroundSprite);
        inventoryWidget->addConstProperty("background_color",&InventoryWidget::backgroundColor);
        inventoryWidget->addConstProperty("margin",&InventoryWidget::margin);
        inventoryWidget->addConstProperty("spacing",&InventoryWidget::spacing);
        inventoryWidget->addConstProperty("columns",&InventoryWidget::columns);
        inventoryWidget->addConstProperty("item_slot",&InventoryWidget::itemSlot);
        inventoryWidget->addConstProperty("tooltip_text_title",&InventoryWidget::tooltipTextTitle);
        inventoryWidget->setParent(widget);

        TypeInfo* toolbarWidget = registry.addTypeInfo<ToolbarWidget>("toolbar_widget");
        toolbarWidget->constructorFunction = [&]() { return std::make_unique<ToolbarWidget>(); };
        //toolbarWidget->parent = widget;
        toolbarWidget->addConstProperty("item_slot_sprite",&ToolbarWidget::itemSlotSprite);
        toolbarWidget->addConstProperty("sprite",&ToolbarWidget::sprite);
        toolbarWidget->addConstProperty("selector_sprite",&ToolbarWidget::selectorSprite);
        toolbarWidget->addConstProperty("item_slot",&ToolbarWidget::itemSlot);
        toolbarWidget->addConstProperty("slot_size",&ToolbarWidget::slotSize);
        toolbarWidget->addConstProperty("slot_gap",&ToolbarWidget::slotGap);
        toolbarWidget->addConstProperty("slot_height",&ToolbarWidget::slotHeight);
        toolbarWidget->addConstProperty("selector_size",&ToolbarWidget::selectorSize);
        toolbarWidget->setParent(widget);

        TypeInfo* playerWidget = registry.addTypeInfo<PlayerWidget>("player_widget");
        //playerWidget->parent = widget;
        playerWidget->constructorFunction = [&]() { return std::make_unique<PlayerWidget>(); };
        playerWidget->addConstProperty("cursor_rect_sprite",&PlayerWidget::cursorRectSprite);
        playerWidget->addConstProperty("inventory_widget",&PlayerWidget::inventoryWidget);
        playerWidget->addConstProperty("inventory_size",&PlayerWidget::inventorySize);
        playerWidget->addConstProperty("toolbar_widget",&PlayerWidget::toolbarWidget);
        playerWidget->addConstProperty("cursor_slot_widget",&PlayerWidget::cursorSlotWidget);
        playerWidget->addConstProperty("tooltip_widget",&PlayerWidget::tooltipWidget);
        playerWidget->addConstProperty("speed_text",&PlayerWidget::speedText);
        playerWidget->addConstProperty("cursor_slot_size",&PlayerWidget::cursorSlotSize);
        playerWidget->addConstProperty("cursor_rect_length",&PlayerWidget::cursorRectLength);
        playerWidget->addConstProperty("cursor_rect_width",&PlayerWidget::cursorRectWidth);
        playerWidget->addConstProperty("character_panel_size",&PlayerWidget::characterPanelSize);
        playerWidget->addConstProperty("recipe_slot",&PlayerWidget::recipeSlot);
        playerWidget->addConstProperty("oxygen_bar",&PlayerWidget::oxygenBar);
        playerWidget->addConstProperty("inventory_bar",&PlayerWidget::inventoryBar);
        playerWidget->addConstProperty("health_bar",&PlayerWidget::healthBar);
        playerWidget->setParent(widget);

        TypeInfo* furnaceWidget = registry.addTypeInfo<FurnaceWidget>("furnace_widget");
        //furnaceWidget->parent = widget;
        furnaceWidget->constructorFunction = [&]() { return std::make_unique<FurnaceWidget>(); };
        furnaceWidget->addConstProperty("solid",&FurnaceWidget::solid);
        furnaceWidget->addConstProperty("font",&FurnaceWidget::font);
        furnaceWidget->addConstProperty("size",&FurnaceWidget::size);
        furnaceWidget->addConstProperty("padding",&FurnaceWidget::padding);
        furnaceWidget->addConstProperty("spacing",&FurnaceWidget::spacing);
        furnaceWidget->addConstProperty("slot_size",&FurnaceWidget::slotSize);
        furnaceWidget->addConstProperty("bar_width",&FurnaceWidget::barWidth);
        furnaceWidget->addConstProperty("item_slot",&FurnaceWidget::itemSlot);
        furnaceWidget->addConstProperty("recipe_group",&FurnaceWidget::recipeGroup);
        furnaceWidget->addConstProperty("tooltip_text_title",&FurnaceWidget::tooltipTextTitle);
        furnaceWidget->setParent(widget);

        TypeInfo* itemSlotWidget = registry.addTypeInfo<ItemSlotWidget>("item_slot_widget");
        //itemSlotWidget->parent = widget;
        itemSlotWidget->constructorFunction = [&]() { return std::make_unique<ItemSlotWidget>(); };
        itemSlotWidget->addConstProperty("sprite",&ItemSlotWidget::sprite);
        itemSlotWidget->addConstProperty("bar_sprite",&ItemSlotWidget::barSprite);
        itemSlotWidget->addConstProperty("color",&ItemSlotWidget::color);
        itemSlotWidget->addConstProperty("text",&ItemSlotWidget::textWidget);
        itemSlotWidget->addConstProperty("bar_width",&ItemSlotWidget::barWidth);
        itemSlotWidget->addConstProperty("padding",&ItemSlotWidget::padding);
        itemSlotWidget->setParent(widget);

        TypeInfo* recipeSlotWidget = registry.addTypeInfo<RecipeSlotWidget>("recipe_slot_widget");
        //itemSlotWidget->parent = widget;
        recipeSlotWidget->constructorFunction = [&]() { return std::make_unique<RecipeSlotWidget>(); };
        recipeSlotWidget->addConstProperty("sprite",&RecipeSlotWidget::sprite);
        recipeSlotWidget->addConstProperty("color",&RecipeSlotWidget::color);
        recipeSlotWidget->addConstProperty("text",&RecipeSlotWidget::text);
        recipeSlotWidget->addConstProperty("padding",&RecipeSlotWidget::padding);
        recipeSlotWidget->setParent(widget);

        TypeInfo* recipeGroupWidget = registry.addTypeInfo<RecipeGroupWidget>("recipe_group_widget");
        recipeGroupWidget->constructorFunction = [&]() { return std::make_unique<RecipeGroupWidget>(); };
        
        recipeGroupWidget->addConstProperty("background_sprite",&RecipeGroupWidget::backgroundSprite);
        recipeGroupWidget->addConstProperty("background_color",&RecipeGroupWidget::backgroundColor);
        recipeGroupWidget->addConstProperty("margin",&RecipeGroupWidget::margin);
        recipeGroupWidget->addConstProperty("spacing",&RecipeGroupWidget::spacing);
        recipeGroupWidget->addConstProperty("columns",&RecipeGroupWidget::columns);
        recipeGroupWidget->addConstProperty("recipe_slot",&RecipeGroupWidget::recipeSlot);

        recipeGroupWidget->setParent(widget);


        TypeInfo* textWidget = registry.addTypeInfo<TextWidget>("text_widget");
        //textWidget->parent = widget;
        textWidget->constructorFunction = [&]() { return std::make_unique<TextWidget>(); };
        textWidget->addConstProperty("height",&TextWidget::height);
        textWidget->addConstProperty("ratio",&TextWidget::ratio);
        textWidget->addConstProperty("spacing",&TextWidget::spacing);
        textWidget->addConstProperty("color",&TextWidget::color);
        textWidget->addConstProperty("font",&TextWidget::font);
        textWidget->setParent(widget);

        TypeInfo* batteryPreviewWidget = registry.addTypeInfo<BatteryPreviewWidget>("battery_preview_widget");
        //textWidget->parent = widget;
        batteryPreviewWidget->constructorFunction = [&]() { return std::make_unique<BatteryPreviewWidget>(); };
        batteryPreviewWidget->addConstProperty("text_widget",&BatteryPreviewWidget::textWidget);
        batteryPreviewWidget->addConstProperty("main_panel",&BatteryPreviewWidget::mainPanel);
        batteryPreviewWidget->setParent(widget);

        TypeInfo* panelWidget = registry.addTypeInfo<PanelWidget>("panel_widget");
        //textWidget->parent = widget;
        panelWidget->constructorFunction = [&]() { return std::make_unique<PanelWidget>(); };
        panelWidget->addConstProperty("position",&PanelWidget::position);
        panelWidget->addConstProperty("size",&PanelWidget::size);
        panelWidget->addConstProperty("anchor",&PanelWidget::anchor);
        panelWidget->addConstProperty("pivot",&PanelWidget::pivot);
        panelWidget->addConstProperty("sprite",&PanelWidget::sprite);
        panelWidget->addConstProperty("color",&PanelWidget::color);
        panelWidget->setParent(widget);


        TypeInfo* progressBarWidget = registry.addTypeInfo<ProgressBarWidget>("progress_bar_widget");
        //textWidget->parent = widget;
        progressBarWidget->constructorFunction = [&]() { return std::make_unique<ProgressBarWidget>(); };
        progressBarWidget->addConstProperty("position",&ProgressBarWidget::position);
        progressBarWidget->addConstProperty("size",&ProgressBarWidget::size);
        progressBarWidget->addConstProperty("anchor",&ProgressBarWidget::anchor);
        progressBarWidget->addConstProperty("pivot",&ProgressBarWidget::pivot);
        progressBarWidget->addConstProperty("sprite",&ProgressBarWidget::sprite);
        progressBarWidget->addConstProperty("color",&ProgressBarWidget::color);
        progressBarWidget->addConstProperty("background_sprite",&ProgressBarWidget::backgroundSprite);
        progressBarWidget->addConstProperty("background_color",&ProgressBarWidget::backgroundColor);
        progressBarWidget->setParent(widget);

        TypeInfo* containerWidget = registry.addTypeInfo<ContainerWidget>("container_widget");
        //furnaceWidget->parent = widget;
        containerWidget->constructorFunction = [&]() { return std::make_unique<ContainerWidget>(); };
        containerWidget->addConstProperty("solid",&ContainerWidget::solid);
        containerWidget->addConstProperty("size",&ContainerWidget::size);
        containerWidget->addConstProperty("padding",&ContainerWidget::padding);
        containerWidget->addConstProperty("spacing",&ContainerWidget::spacing);
        containerWidget->addConstProperty("margin",&ContainerWidget::margin);
        containerWidget->addConstProperty("columns",&ContainerWidget::columns);
        containerWidget->addConstProperty("item_slot",&ContainerWidget::itemSlot);
        containerWidget->addConstProperty("tooltip_text_title",&ContainerWidget::tooltipTextTitle);
        containerWidget->setParent(widget);

        TypeInfo* drillWidget = registry.addTypeInfo<DrillWidget>("drill_widget");
        drillWidget->constructorFunction = [&]() { return std::make_unique<DrillWidget>(); };
        drillWidget->addConstProperty("size",&DrillWidget::size);
        drillWidget->addConstProperty("padding",&DrillWidget::padding);
        drillWidget->addConstProperty("inventory",&DrillWidget::inventory);
        drillWidget->setParent(widget);

        TypeInfo* tooltipWidget = registry.addTypeInfo<TooltipWidget>("tooltip_widget");
        tooltipWidget->constructorFunction = [&]() { return std::make_unique<TooltipWidget>(); };
        tooltipWidget->addConstProperty("background_sprite",&TooltipWidget::backgroundSprite);
        tooltipWidget->addConstProperty("background_color",&TooltipWidget::backgroundColor);
        tooltipWidget->addConstProperty("text_widget",&TooltipWidget::textWidget);
        tooltipWidget->addConstProperty("padding",&TooltipWidget::padding);
        tooltipWidget->addConstProperty("margin",&TooltipWidget::margin);
        tooltipWidget->setParent(widget);

        TypeInfo* font = registry.addTypeInfo<Font>("font");

        WIDGET_TYPE(BlockWidget<CrafterBlock>, blockWidget_Furnace);
        WIDGET_TYPE(ActorWidget<Character>, actorWidget_Character);
        WIDGET_TYPE(BlockWidget<ContainerBlock>, blockWidget_Container);
        WIDGET_TYPE(BlockWidget<DrillBlock>, blockWidget_Drill);
        WIDGET_TYPE(BlockWidget<BatteryBlock>, blockWidget_Battery);


    }

}