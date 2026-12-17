#include <Geode/Geode.hpp>
#include <Geode/ObjectIDs.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr float CLUSTER_GAP = 24.f;
    constexpr unsigned int MAX_ACCENTS_PER_STRUCTURE = 64;
    constexpr int AUTODECO_TAG = 191917;
    ccColor3B const SHADOW_COLOR = {45, 16, 98};

    struct StructureBounds {
        float minX;
        float minY;
        float maxX;
        float maxY;
    };

    StructureBounds boundsFor(CCRect const& rect) {
        return {
            rect.origin.x,
            rect.origin.y,
            rect.origin.x + rect.size.width,
            rect.origin.y + rect.size.height
        };
    }

    void mergeBounds(StructureBounds& into, StructureBounds const& other) {
        into.minX = std::min(into.minX, other.minX);
        into.minY = std::min(into.minY, other.minY);
        into.maxX = std::max(into.maxX, other.maxX);
        into.maxY = std::max(into.maxY, other.maxY);
    }

    bool boundsTouch(StructureBounds const& a, StructureBounds const& b) {
        return a.minX <= b.maxX + CLUSTER_GAP &&
            a.maxX + CLUSTER_GAP >= b.minX &&
            a.minY <= b.maxY + CLUSTER_GAP &&
            a.maxY + CLUSTER_GAP >= b.minY;
    }

    bool addDecorationObject(
        LevelEditorLayer* layer,
        int objectID,
        CCPoint position,
        float width,
        float height,
        float rotation,
        ccColor3B color,
        unsigned char opacity
    ) {
        auto* accent = layer->createObject(objectID, position, false);
        if (!accent) {
            return false;
        }

        accent->setTag(AUTODECO_TAG);
        auto const size = accent->getContentSize();
        accent->setScaleX(width / std::max(size.width, 1.f));
        accent->setScaleY(height / std::max(size.height, 1.f));
        accent->setRotation(rotation);
        accent->setOpacity(opacity);
        accent->setObjectColor(color);
        accent->setGlowColor(color);
        accent->setGlowOpacity(opacity);
        accent->setColor(color);
        return true;
    }

    void addStyledSegment(
        LevelEditorLayer* layer,
        CCPoint start,
        CCPoint end,
        float thickness,
        ccColor3B color,
        unsigned int& added
    ) {
        if (added + 2 > MAX_ACCENTS_PER_STRUCTURE) {
            return;
        }

        auto const dx = end.x - start.x;
        auto const dy = end.y - start.y;
        auto const length = std::sqrt(dx * dx + dy * dy);
        auto const angle = std::atan2(dy, dx) * 180.f / 3.14159265f;
        CCPoint const center = {(start.x + end.x) / 2.f, (start.y + end.y) / 2.f};

        if (addDecorationObject(
            layer,
            ObjectID::StraightMediumGlow,
            center,
            length + thickness * 2.f,
            thickness * 2.5f,
            angle,
            SHADOW_COLOR,
            150
        )) {
            ++added;
        }
        if (added < MAX_ACCENTS_PER_STRUCTURE &&
            addDecorationObject(
                layer,
                ObjectID::StraightMediumGlow,
                center,
                length,
                thickness,
                angle,
                color,
                255
            )) {
            ++added;
        }
    }

    void addDetail(
        LevelEditorLayer* layer,
        CCPoint position,
        float size,
        float rotation,
        ccColor3B color,
        unsigned int& added
    ) {
        if (added >= MAX_ACCENTS_PER_STRUCTURE) {
            return;
        }
        if (addDecorationObject(
            layer,
            ObjectID::ColoredConnectedDiamonds,
            position,
            size,
            size,
            rotation,
            color,
            255
        )) {
            ++added;
        }
    }

    void addFrame(
        LevelEditorLayer* layer,
        StructureBounds const& bounds,
        float padding,
        float thickness,
        ccColor3B color,
        unsigned int& added
    ) {
        auto const left = bounds.minX - padding;
        auto const right = bounds.maxX + padding;
        auto const bottom = bounds.minY - padding;
        auto const top = bounds.maxY + padding;

        addStyledSegment(layer, {left, bottom}, {right, bottom}, thickness, color, added);
        addStyledSegment(layer, {left, top}, {right, top}, thickness, color, added);
        addStyledSegment(layer, {left, bottom}, {left, top}, thickness, color, added);
        addStyledSegment(layer, {right, bottom}, {right, top}, thickness, color, added);
    }

    unsigned int decorateStructure(LevelEditorLayer* layer, StructureBounds const& bounds) {
        auto const width = std::max(0.f, bounds.maxX - bounds.minX);
        auto const height = std::max(0.f, bounds.maxY - bounds.minY);
        auto const span = std::max({width, height, 36.f});
        auto const outerPadding = std::clamp(span * 0.48f, 28.f, 96.f);
        auto const innerPadding = outerPadding * 0.56f;
        auto const thickness = std::clamp(span * 0.055f, 3.5f, 8.f);
        auto const centerX = (bounds.minX + bounds.maxX) / 2.f;
        auto const centerY = (bounds.minY + bounds.maxY) / 2.f;
        auto const topY = bounds.maxY + outerPadding;
        auto const spireBaseY = topY + thickness * 2.f;
        auto const spirePeakY = spireBaseY + outerPadding * 0.8f;
        auto const spireHalfWidth = std::max(width * 0.28f, span * 0.18f);
        unsigned int added = 0;

        addFrame(layer, bounds, outerPadding, thickness, {203, 54, 255}, added);
        addFrame(layer, bounds, innerPadding, thickness * 0.65f, {58, 220, 255}, added);

        addStyledSegment(
            layer,
            {centerX - spireHalfWidth, spireBaseY},
            {centerX, spirePeakY},
            thickness,
            {226, 73, 255},
            added
        );
        addStyledSegment(
            layer,
            {centerX, spirePeakY},
            {centerX + spireHalfWidth, spireBaseY},
            thickness,
            {226, 73, 255},
            added
        );

        auto const cornerSize = std::clamp(span * 0.12f, 14.f, 28.f);
        for (auto const x : {bounds.minX - outerPadding, bounds.maxX + outerPadding}) {
            for (auto const y : {bounds.minY - outerPadding, bounds.maxY + outerPadding}) {
                if (added >= MAX_ACCENTS_PER_STRUCTURE) {
                    break;
                }
                if (addDecorationObject(
                    layer,
                    ObjectID::MechanicalColoredSquare,
                    {x, y},
                    cornerSize,
                    cornerSize,
                    45.f,
                    {203, 54, 255},
                    255
                )) {
                    ++added;
                }
            }
        }

        auto const diamondRadius = std::max(thickness * 2.5f, 10.f);
        for (auto const side : {-1.f, 1.f}) {
            auto const diamondX = centerX + side * (width / 2.f + outerPadding * 0.72f);
            CCPoint const top = {diamondX, centerY + diamondRadius};
            CCPoint const right = {diamondX + diamondRadius, centerY};
            CCPoint const bottom = {diamondX, centerY - diamondRadius};
            CCPoint const left = {diamondX - diamondRadius, centerY};
            addStyledSegment(layer, top, right, thickness * 0.7f, {58, 220, 255}, added);
            addStyledSegment(layer, right, bottom, thickness * 0.7f, {58, 220, 255}, added);
            addStyledSegment(layer, bottom, left, thickness * 0.7f, {58, 220, 255}, added);
            addStyledSegment(layer, left, top, thickness * 0.7f, {58, 220, 255}, added);
            addDetail(layer, {diamondX, centerY}, diamondRadius, 0.f, {58, 220, 255}, added);
        }

        return added;
    }

    std::vector<StructureBounds> collectStructures(CCArray* selectedObjects) {
        std::vector<StructureBounds> objects;
        if (!selectedObjects) {
            return objects;
        }

        objects.reserve(selectedObjects->count());
        for (unsigned int i = 0; i < selectedObjects->count(); ++i) {
            auto* object = static_cast<GameObject*>(selectedObjects->objectAtIndex(i));
            if (!object || object->getTag() == AUTODECO_TAG) {
                continue;
            }

            auto const rect = object->getObjectRect();
            if (rect.size.width <= 0.f || rect.size.height <= 0.f) {
                continue;
            }
            objects.push_back(boundsFor(rect));
        }

        std::vector<StructureBounds> structures;
        std::vector<bool> included(objects.size(), false);
        for (size_t i = 0; i < objects.size(); ++i) {
            if (included[i]) {
                continue;
            }

            included[i] = true;
            auto structure = objects[i];
            bool expanded = true;
            while (expanded) {
                expanded = false;
                for (size_t j = 0; j < objects.size(); ++j) {
                    if (!included[j] && boundsTouch(structure, objects[j])) {
                        included[j] = true;
                        mergeBounds(structure, objects[j]);
                        expanded = true;
                    }
                }
            }
            structures.push_back(structure);
        }

        if (structures.size() > 1) {
            auto largestSpan = 0.f;
            for (auto const& structure : structures) {
                largestSpan = std::max(
                    largestSpan,
                    std::max(structure.maxX - structure.minX, structure.maxY - structure.minY)
                );
            }
            auto const minimumRelatedSpan = largestSpan * 0.2f;
            structures.erase(
                std::remove_if(
                    structures.begin(),
                    structures.end(),
                    [minimumRelatedSpan](StructureBounds const& structure) {
                        auto const span = std::max(
                            structure.maxX - structure.minX,
                            structure.maxY - structure.minY
                        );
                        return span < minimumRelatedSpan;
                    }
                ),
                structures.end()
            );
        }

        return structures;
    }

    void clearPreviousDecorations(LevelEditorLayer* layer) {
        std::vector<GameObject*> previous;
        if (!layer->m_objects) {
            return;
        }

        for (unsigned int i = 0; i < layer->m_objects->count(); ++i) {
            auto* object = static_cast<GameObject*>(layer->m_objects->objectAtIndex(i));
            if (object && object->getTag() == AUTODECO_TAG) {
                previous.push_back(object);
            }
        }
        for (auto* object : previous) {
            layer->removeObject(object, true);
        }
    }
}

class $modify(FreeAutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) {
            return false;
        }

        auto* menu = CCMenu::create();
        auto const iconPath = (Mod::get()->getResourcesDir() / "autodeco-icon.png").string();
        auto* sprite = CCSprite::create(iconPath.c_str());
        if (!menu || !sprite) {
            log::error("Could not create the Auto Deco editor button");
            return true;
        }

        sprite->setScale(0.15f);
        auto* button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(FreeAutoDecoEditorUI::onAutoDecorate)
        );
        if (!button) {
            log::error("Could not create the Auto Deco editor button");
            return true;
        }

        menu->addChild(button);
        auto const windowSize = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({windowSize.width * 0.36f, windowSize.height - 44.f});
        this->addChild(menu, 100);
        return true;
    }

    void onAutoDecorate(CCObject*) {
        if (!m_editorLayer) {
            Notification::create("The editor is not ready", NotificationIcon::Warning)->show();
            return;
        }

        auto* selectedObjects = m_selectedObjects;
        if ((!selectedObjects || selectedObjects->count() == 0) && m_selectedObject) {
            selectedObjects = CCArray::createWithObject(m_selectedObject);
        }
        if (!selectedObjects || selectedObjects->count() == 0) {
            Notification::create("Select a structure first", NotificationIcon::Warning)->show();
            return;
        }

        auto const structures = collectStructures(selectedObjects);
        clearPreviousDecorations(m_editorLayer);
        unsigned int added = 0;
        for (auto const& structure : structures) {
            added += decorateStructure(m_editorLayer, structure);
        }

        if (added == 0) {
            Notification::create("No decorations could be placed", NotificationIcon::Warning)->show();
            return;
        }
        Notification::create(
            "Auto Deco added " + std::to_string(added) + " accents",
            NotificationIcon::Success
        )->show();
    }
};
