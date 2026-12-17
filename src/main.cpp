#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr float CLUSTER_GAP = 24.f;
    constexpr float ACCENT_MARGIN = 10.f;
    constexpr float ACCENT_SPACING = 42.f;
    constexpr unsigned int MAX_ACCENTS_PER_STRUCTURE = 64;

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

    unsigned int pointCount(float length) {
        auto count = static_cast<unsigned int>(std::ceil(length / ACCENT_SPACING));
        return std::clamp(count, 1u, 16u);
    }

    bool addAccent(LevelEditorLayer* layer, CCPoint position, unsigned int index) {
        auto* accent = layer->createObject(1, position, false);
        if (!accent) {
            return false;
        }

        static constexpr ccColor3B palette[] = {
            {70, 220, 255},
            {255, 205, 85},
            {215, 120, 255}
        };
        accent->setScale(0.25f);
        accent->setOpacity(180);
        accent->setChildColor(palette[index % 3]);
        return true;
    }

    unsigned int decorateStructure(LevelEditorLayer* layer, StructureBounds const& bounds) {
        auto const width = std::max(0.f, bounds.maxX - bounds.minX);
        auto const height = std::max(0.f, bounds.maxY - bounds.minY);
        auto const horizontalCount = pointCount(width);
        auto const verticalCount = pointCount(height);
        unsigned int added = 0;

        auto add = [&](float x, float y) {
            if (added >= MAX_ACCENTS_PER_STRUCTURE) {
                return;
            }
            if (addAccent(layer, {x, y}, added)) {
                ++added;
            }
        };

        for (unsigned int i = 0; i < horizontalCount && added < MAX_ACCENTS_PER_STRUCTURE; ++i) {
            auto const x = bounds.minX + width * (i + 1) / (horizontalCount + 1);
            add(x, bounds.maxY + ACCENT_MARGIN);
            add(x, bounds.minY - ACCENT_MARGIN);
        }

        for (unsigned int i = 0; i < verticalCount && added < MAX_ACCENTS_PER_STRUCTURE; ++i) {
            auto const y = bounds.minY + height * (i + 1) / (verticalCount + 1);
            add(bounds.minX - ACCENT_MARGIN, y);
            add(bounds.maxX + ACCENT_MARGIN, y);
        }

        add(bounds.minX - ACCENT_MARGIN, bounds.minY - ACCENT_MARGIN);
        add(bounds.minX - ACCENT_MARGIN, bounds.maxY + ACCENT_MARGIN);
        add(bounds.maxX + ACCENT_MARGIN, bounds.minY - ACCENT_MARGIN);
        add(bounds.maxX + ACCENT_MARGIN, bounds.maxY + ACCENT_MARGIN);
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
            if (!object) {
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

        return structures;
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
