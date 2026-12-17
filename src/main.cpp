#include <Geode/Geode.hpp>
#include <Geode/ObjectIDs.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr float CLUSTER_GAP = 24.f;
    constexpr unsigned int MAX_ACCENTS_PER_STRUCTURE = 64;
    constexpr int AUTODECO_TAG = 191917;
    constexpr size_t MAX_AI_ELEMENTS = 24;

    struct StructureTheme {
        char const* name;
        ccColor3B primary;
        ccColor3B secondary;
        ccColor3B shadow;
    };

    const std::array<StructureTheme, 4> THEMES {{
        {"Neon", {203, 54, 255}, {58, 220, 255}, {45, 16, 98}},
        {"Frost", {72, 196, 255}, {200, 245, 255}, {20, 65, 110}},
        {"Candy", {255, 74, 164}, {255, 208, 84}, {100, 25, 70}},
        {"Toxic", {125, 255, 66}, {255, 230, 64}, {35, 75, 20}},
    }};

    struct StructureBounds {
        float minX;
        float minY;
        float maxX;
        float maxY;
    };

    enum class AIShape {
        Line,
        Diamond,
        Square
    };

    struct AIElement {
        AIShape shape;
        bool secondaryColor;
        float x1 = 0.f;
        float y1 = 0.f;
        float x2 = 0.f;
        float y2 = 0.f;
        float size = 0.f;
        float width = 0.f;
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
        ccColor3B shadowColor,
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
            shadowColor,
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
        ccColor3B shadowColor,
        unsigned int& added
    ) {
        auto const left = bounds.minX - padding;
        auto const right = bounds.maxX + padding;
        auto const bottom = bounds.minY - padding;
        auto const top = bounds.maxY + padding;

        addStyledSegment(layer, {left, bottom}, {right, bottom}, thickness, color, shadowColor, added);
        addStyledSegment(layer, {left, top}, {right, top}, thickness, color, shadowColor, added);
        addStyledSegment(layer, {left, bottom}, {left, top}, thickness, color, shadowColor, added);
        addStyledSegment(layer, {right, bottom}, {right, top}, thickness, color, shadowColor, added);
    }

    unsigned int decorateStructure(
        LevelEditorLayer* layer,
        StructureBounds const& bounds,
        StructureTheme const& theme
    ) {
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

        addFrame(layer, bounds, outerPadding, thickness, theme.primary, theme.shadow, added);
        addFrame(layer, bounds, innerPadding, thickness * 0.65f, theme.secondary, theme.shadow, added);

        addStyledSegment(
            layer,
            {centerX - spireHalfWidth, spireBaseY},
            {centerX, spirePeakY},
            thickness,
            theme.primary,
            theme.shadow,
            added
        );
        addStyledSegment(
            layer,
            {centerX, spirePeakY},
            {centerX + spireHalfWidth, spireBaseY},
            thickness,
            theme.primary,
            theme.shadow,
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
                    theme.primary,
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
            addStyledSegment(layer, top, right, thickness * 0.7f, theme.secondary, theme.shadow, added);
            addStyledSegment(layer, right, bottom, thickness * 0.7f, theme.secondary, theme.shadow, added);
            addStyledSegment(layer, bottom, left, thickness * 0.7f, theme.secondary, theme.shadow, added);
            addStyledSegment(layer, left, top, thickness * 0.7f, theme.secondary, theme.shadow, added);
            addDetail(layer, {diamondX, centerY}, diamondRadius, 0.f, theme.secondary, added);
        }

        return added;
    }

    std::string escapeJson(std::string_view value) {
        std::string escaped;
        escaped.reserve(value.size());
        for (auto const character : value) {
            switch (character) {
                case '"': escaped += "\\\""; break;
                case '\\': escaped += "\\\\"; break;
                case '\b': escaped += "\\b"; break;
                case '\f': escaped += "\\f"; break;
                case '\n': escaped += "\\n"; break;
                case '\r': escaped += "\\r"; break;
                case '\t': escaped += "\\t"; break;
                default:
                    if (static_cast<unsigned char>(character) < 0x20) {
                        escaped += ' ';
                    } else {
                        escaped += character;
                    }
            }
        }
        return escaped;
    }

    bool readNumber(matjson::Value const& object, char const* key, float& output) {
        auto value = object[key].asDouble();
        if (!value || !std::isfinite(value.unwrap())) {
            return false;
        }
        output = static_cast<float>(value.unwrap());
        return true;
    }

    bool readCoordinate(matjson::Value const& object, char const* key, float& output) {
        return readNumber(object, key, output) && output >= -1.f && output <= 1.f;
    }

    bool parseAIPlan(std::string const& responseText, std::vector<AIElement>& output) {
        auto parsed = matjson::parse(responseText);
        if (!parsed) {
            return false;
        }

        auto elementsValue = parsed.unwrap()["elements"].asArray();
        if (!elementsValue) {
            return false;
        }
        auto const& elements = elementsValue.unwrap();
        if (elements.empty() || elements.size() > MAX_AI_ELEMENTS) {
            return false;
        }

        std::vector<AIElement> plan;
        plan.reserve(elements.size());
        for (auto const& element : elements) {
            auto shapeValue = element["shape"].asString();
            auto colorValue = element["color"].asString();
            if (!shapeValue || !colorValue) {
                return false;
            }

            auto const shape = shapeValue.unwrap();
            auto const color = colorValue.unwrap();
            if (color != "primary" && color != "secondary") {
                return false;
            }

            AIElement item;
            item.secondaryColor = color == "secondary";
            if (shape == "line") {
                item.shape = AIShape::Line;
                if (!readCoordinate(element, "x1", item.x1) ||
                    !readCoordinate(element, "y1", item.y1) ||
                    !readCoordinate(element, "x2", item.x2) ||
                    !readCoordinate(element, "y2", item.y2) ||
                    !readNumber(element, "width", item.width) ||
                    item.width < 0.015f || item.width > 0.12f ||
                    (item.x1 == item.x2 && item.y1 == item.y2)) {
                    return false;
                }
            } else if (shape == "diamond" || shape == "square") {
                item.shape = shape == "diamond" ? AIShape::Diamond : AIShape::Square;
                if (!readCoordinate(element, "x", item.x1) ||
                    !readCoordinate(element, "y", item.y1) ||
                    !readNumber(element, "size", item.size) ||
                    item.size < 0.05f || item.size > 0.3f) {
                    return false;
                }
            } else {
                return false;
            }
            plan.push_back(item);
        }

        output = std::move(plan);
        return true;
    }

    unsigned int decorateWithAI(
        LevelEditorLayer* layer,
        StructureBounds const& bounds,
        StructureTheme const& theme,
        std::vector<AIElement> const& plan
    ) {
        auto const width = std::max(0.f, bounds.maxX - bounds.minX);
        auto const height = std::max(0.f, bounds.maxY - bounds.minY);
        auto const span = std::max({width, height, 36.f});
        auto const centerX = (bounds.minX + bounds.maxX) / 2.f;
        auto const centerY = (bounds.minY + bounds.maxY) / 2.f;
        unsigned int added = 0;

        for (auto const& element : plan) {
            auto const color = element.secondaryColor ? theme.secondary : theme.primary;
            auto const x1 = centerX + element.x1 * width / 2.f;
            auto const y1 = centerY + element.y1 * height / 2.f;
            if (element.shape == AIShape::Line) {
                auto const x2 = centerX + element.x2 * width / 2.f;
                auto const y2 = centerY + element.y2 * height / 2.f;
                addStyledSegment(
                    layer,
                    {x1, y1},
                    {x2, y2},
                    span * element.width,
                    color,
                    theme.shadow,
                    added
                );
            } else if (element.shape == AIShape::Diamond) {
                addDetail(layer, {x1, y1}, span * element.size, 0.f, color, added);
            } else if (added < MAX_ACCENTS_PER_STRUCTURE) {
                auto const size = span * element.size;
                if (addDecorationObject(
                    layer,
                    ObjectID::MechanicalColoredSquare,
                    {x1, y1},
                    size,
                    size,
                    45.f,
                    color,
                    255
                )) {
                    ++added;
                }
            }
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

class AutoDecoStudio final : public geode::Popup {
protected:
    EditorUI* m_editor = nullptr;
    LevelEditorLayer* m_layer = nullptr;
    geode::TextInput* m_prompt = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    CCMenuItemSpriteExtra* m_generateButton = nullptr;
    CCMenuItemSpriteExtra* m_applyAIButton = nullptr;
    std::array<CCMenuItemSpriteExtra*, 4> m_themeButtons {};
    size_t m_themeIndex = 0;
    std::vector<AIElement> m_aiPlan;
    geode::async::TaskHolder<web::WebResponse> m_request;

    bool init(EditorUI* editor, LevelEditorLayer* layer) {
        if (!geode::Popup::init(460.f, 380.f)) {
            return false;
        }
        m_editor = editor;
        m_layer = layer;
        setTitle("AUTO DECO STUDIO", "goldFont.fnt", 0.62f);

        auto const size = m_mainLayer->getContentSize();
        auto* themeLabel = CCLabelBMFont::create("CHOOSE A COLOR PALETTE", "bigFont.fnt");
        themeLabel->setScale(0.42f);
        themeLabel->setPosition({size.width / 2.f, size.height - 52.f});
        m_mainLayer->addChild(themeLabel);

        auto* themeMenu = CCMenu::create();
        themeMenu->setPosition({size.width / 2.f, size.height - 86.f});
        for (size_t i = 0; i < THEMES.size(); ++i) {
            auto* sprite = ButtonSprite::create(
                THEMES[i].name,
                "bigFont.fnt",
                "GJ_button_01.png",
                0.62f
            );
            if (!sprite) {
                return false;
            }
            sprite->setColor(THEMES[i].primary);
            auto* button = CCMenuItemSpriteExtra::create(
                sprite,
                this,
                menu_selector(AutoDecoStudio::onThemeSelected)
            );
            if (!button) {
                return false;
            }
            button->setTag(static_cast<int>(i));
            button->setScale(i == m_themeIndex ? 1.08f : 1.f);
            button->setPosition({(static_cast<float>(i) - 1.5f) * 100.f, 0.f});
            m_themeButtons[i] = button;
            themeMenu->addChild(button);
        }
        m_mainLayer->addChild(themeMenu);

        auto* promptLabel = CCLabelBMFont::create("GEMINI PROMPT", "bigFont.fnt");
        promptLabel->setScale(0.4f);
        promptLabel->setAnchorPoint({0.f, 0.5f});
        promptLabel->setPosition({24.f, size.height - 128.f});
        m_mainLayer->addChild(promptLabel);

        m_prompt = geode::TextInput::createMultiline(
            {408.f, 84.f},
            "Describe the look you want...",
            "chatFont.fnt"
        );
        if (!m_prompt) {
            return false;
        }
        m_prompt->setMaxCharCount(500);
        m_prompt->setWrap(true);
        m_prompt->setFontScale(0.62f);
        m_prompt->setPadding({9.f, 7.f});
        m_prompt->setTextColor({235, 239, 255, 255});
        m_prompt->setPlaceholderColor({145, 153, 183, 255});
        m_prompt->setSelectionColor({80, 120, 255, 150});
        m_prompt->setCaretColor({205, 190, 255, 255});
        m_prompt->setPosition({size.width / 2.f, size.height - 185.f});
        m_prompt->setEnterCallback([this](std::string const&) {
            onGenerate();
        });
        m_mainLayer->addChild(m_prompt);

        auto* promptHint = CCLabelBMFont::create(
            "Press ENTER to send your prompt. Local styles work offline.",
            "chatFont.fnt"
        );
        promptHint->setScale(0.34f);
        promptHint->setAnchorPoint({0.f, 0.5f});
        promptHint->setPosition({25.f, size.height - 242.f});
        m_mainLayer->addChild(promptHint);

        m_status = CCLabelBMFont::create("Ready. Select a style or enter a prompt.", "bigFont.fnt");
        m_status->setScale(0.36f);
        m_status->setColor({190, 220, 255});
        m_status->setPosition({size.width / 2.f, size.height - 267.f});
        m_mainLayer->addChild(m_status);

        auto* actionMenu = CCMenu::create();
        actionMenu->setPosition({size.width / 2.f, 68.f});
        auto* generateSprite = ButtonSprite::create(
            "GENERATE",
            "bigFont.fnt",
            "GJ_button_01.png",
            0.68f
        );
        auto* localSprite = ButtonSprite::create(
            "LOCAL STYLE",
            "bigFont.fnt",
            "GJ_button_02.png",
            0.62f
        );
        auto* applySprite = ButtonSprite::create(
            "APPLY AI",
            "bigFont.fnt",
            "GJ_button_03.png",
            0.68f
        );
        if (!generateSprite || !localSprite || !applySprite) {
            return false;
        }
        generateSprite->setColor({185, 143, 255});
        m_generateButton = CCMenuItemSpriteExtra::create(
            generateSprite,
            this,
            menu_selector(AutoDecoStudio::onGenerate)
        );
        auto* localButton = CCMenuItemSpriteExtra::create(
            localSprite,
            this,
            menu_selector(AutoDecoStudio::onApplyLocal)
        );
        m_applyAIButton = CCMenuItemSpriteExtra::create(
            applySprite,
            this,
            menu_selector(AutoDecoStudio::onApplyAI)
        );
        if (!m_generateButton || !localButton || !m_applyAIButton) {
            return false;
        }
        m_applyAIButton->setEnabled(false);
        m_generateButton->setPosition({-138.f, 0.f});
        localButton->setPosition({0.f, 0.f});
        m_applyAIButton->setPosition({138.f, 0.f});
        actionMenu->addChild(m_generateButton);
        actionMenu->addChild(localButton);
        actionMenu->addChild(m_applyAIButton);
        m_mainLayer->addChild(actionMenu);

        auto* privacyLabel = CCLabelBMFont::create(
            "Your prompt and format rules go to Google; no level data is sent.",
            "chatFont.fnt"
        );
        privacyLabel->setScale(0.3f);
        privacyLabel->setPosition({size.width / 2.f, 23.f});
        m_mainLayer->addChild(privacyLabel);
        return true;
    }

    void setStatus(std::string const& text) {
        if (m_status) {
            m_status->setString(text.c_str());
        }
    }

    void onThemeSelected(CCObject* sender) {
        auto const index = static_cast<CCNode*>(sender)->getTag();
        if (index < 0 || static_cast<size_t>(index) >= THEMES.size()) {
            setStatus("Could not select that palette.");
            return;
        }
        m_themeIndex = static_cast<size_t>(index);
        for (size_t i = 0; i < m_themeButtons.size(); ++i) {
            m_themeButtons[i]->setScale(i == m_themeIndex ? 1.08f : 1.f);
        }
        setStatus(std::string("Palette selected: ") + THEMES[m_themeIndex].name);
    }

    bool getStructures(std::vector<StructureBounds>& structures) {
        if (!m_editor || !m_layer) {
            setStatus("The editor is no longer available.");
            return false;
        }
        auto* selectedObjects = m_editor->m_selectedObjects;
        if ((!selectedObjects || selectedObjects->count() == 0) && m_editor->m_selectedObject) {
            selectedObjects = CCArray::createWithObject(m_editor->m_selectedObject);
        }
        structures = collectStructures(selectedObjects);
        if (structures.empty()) {
            setStatus("Select a structure before applying decorations.");
            return false;
        }
        return true;
    }

    void onApplyLocal(CCObject* = nullptr) {
        std::vector<StructureBounds> structures;
        if (!getStructures(structures)) {
            return;
        }

        clearPreviousDecorations(m_layer);
        unsigned int added = 0;
        for (auto const& structure : structures) {
            added += decorateStructure(m_layer, structure, THEMES[m_themeIndex]);
        }
        if (added == 0) {
            setStatus("No decorations could be placed.");
            return;
        }
        setStatus("Local style applied.");
        Notification::create(
            "Auto Deco added " + std::to_string(added) + " accents",
            NotificationIcon::Success
        )->show();
    }

    void onApplyAI(CCObject* = nullptr) {
        if (m_aiPlan.empty()) {
            setStatus("Generate a Gemini design first.");
            return;
        }
        std::vector<StructureBounds> structures;
        if (!getStructures(structures)) {
            return;
        }

        clearPreviousDecorations(m_layer);
        unsigned int added = 0;
        for (auto const& structure : structures) {
            added += decorateWithAI(m_layer, structure, THEMES[m_themeIndex], m_aiPlan);
        }
        if (added == 0) {
            setStatus("No AI decorations could be placed.");
            return;
        }
        setStatus("Gemini design applied.");
        Notification::create(
            "Auto Deco added " + std::to_string(added) + " accents",
            NotificationIcon::Success
        )->show();
    }

    void onGenerate(CCObject* = nullptr) {
        auto const apiKey = Mod::get()->getSettingValue<std::string>("gemini-api-key");
        if (apiKey.empty()) {
            setStatus("Add your key in the mod settings first.");
            return;
        }
        auto const prompt = m_prompt->getString();
        if (prompt.empty()) {
            setStatus("Enter a short decoration prompt.");
            return;
        }

        auto const fullPrompt =
            "Create an original Geometry Dash editor decoration plan for the user's request. "
            "Return JSON only with this exact shape: {\"elements\":[{\"shape\":\"line\","
            "\"x1\":-1,\"y1\":-1,\"x2\":1,\"y2\":1,\"width\":0.04,\"color\":\"primary\"}]}. "
            "Allowed shapes: line, diamond, square. For line use x1,y1,x2,y2,width; "
            "for diamond or square use x,y,size. All coordinates must be between -1 and 1. "
            "Line width must be between 0.015 and 0.12. Size must be between 0.05 and 0.3. "
            "Color must be primary or secondary. Return 1 to 24 elements, no markdown. "
            "The mod validates every field and draws only these built-in shapes. User request: " + prompt;
        auto const payload =
            "{\"model\":\"gemini-4-hydrogen\",\"input\":\"" + escapeJson(fullPrompt) +
            "\",\"generation_config\":{\"max_output_tokens\":2048,"
            "\"thinking_level\":\"minimal\"},\"store\":false}";

        m_aiPlan.clear();
        m_applyAIButton->setEnabled(false);
        m_generateButton->setEnabled(false);
        setStatus("Contacting Gemini...");
        auto request = web::WebRequest();
        request
            .header("Content-Type", "application/json")
            .header("x-goog-api-key", apiKey)
            .header("Api-Revision", "2026-05-20")
            .bodyString(payload);
        m_request.spawn(
            request.post("https://generativelanguage.googleapis.com/v1beta/interactions"),
            [this](web::WebResponse response) {
                m_generateButton->setEnabled(true);
                if (!response.ok()) {
                    setStatus("Gemini request failed (HTTP " + std::to_string(response.code()) + ").");
                    return;
                }
                auto responseJson = response.json();
                if (!responseJson) {
                    setStatus("Gemini returned an unreadable response.");
                    return;
                }

                auto textValue = responseJson.unwrap()["output_text"].asString();
                if (!textValue) {
                    setStatus("Gemini returned no design.");
                    return;
                }
                if (!parseAIPlan(textValue.unwrap(), m_aiPlan)) {
                    setStatus("Gemini's design did not match the safe format.");
                    return;
                }
                m_applyAIButton->setEnabled(true);
                setStatus("Design ready. Press APPLY AI to add it.");
            }
        );
    }

public:
    static AutoDecoStudio* create(EditorUI* editor, LevelEditorLayer* layer) {
        auto* popup = new AutoDecoStudio();
        if (popup && popup->init(editor, layer)) {
            popup->autorelease();
            return popup;
        }
        CC_SAFE_DELETE(popup);
        return nullptr;
    }
};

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

        auto* popup = AutoDecoStudio::create(this, m_editorLayer);
        if (!popup) {
            Notification::create("Could not open Auto Deco Studio", NotificationIcon::Warning)->show();
            return;
        }
        popup->show();
    }
};
