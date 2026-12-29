// Flex panels (flexpanel_*) and the UI layers laid out with them (GameMaker 2024 and later).
#pragma once

#include <yoga/Yoga.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Runner.h"

namespace gm {

struct FlexItem;

// A panel: Yoga's node and what GameMaker keeps with it.
struct FlexNode {
    int32_t id = 0;
    YGNodeRef yg = nullptr;
    std::string name;
    bool named = false;
    Value data;  // a struct, made when first asked for
    bool hasFlex = false;
    float flex = 0;
    int direction = -1;  // YGDirection; -1 not set
    int clips = -1;      // -1 not set
    std::vector<std::unique_ptr<FlexItem>> items;
    Value measure;          // flexpanel_node_set_measure_function
    int32_t measureSelf = -1;  // the instance that set it
    bool layerRoot = false;
};

// Something on a UI layer, inside a panel.
struct FlexItem {
    ElementType type = ElementType::Instance;
    double order = 0;       // drawn from high to low
    int32_t asset = -1;     // object, sprite, sequence or font
    double x = 0, y = 0, xscale = 1, yscale = 1, angle = 0;
    uint32_t colour = 0xFFFFFFFF;  // ABGR
    double speed = 1, index = 0;   // image speed and index; head position of a sequence
    double speedType = 0;
    std::string name;
    TextElement text;
    Value variables;  // instanceVariables: set before the instance's Create event
    int32_t instanceId = -1, createCode = -1, preCreateCode = -1;  // from the room editor

    bool visible = true, stretchWidth = false, stretchHeight = false, tileH = false, tileV = false, keepAspect = false;
    int anchor = 0;  // 0..8, row by row from the top left
    bool shown = true;     // no panel around it is display: none
    int32_t element = -1;  // on the layer, once it's there
};

class UILayers {
public:
    struct Rect {
        double left = 0, top = 0, right = 0, bottom = 0;
    };
    struct UILayer {
        int32_t layer = -1;
        FlexNode* root = nullptr;
        double x = 0, y = 0;  // layer_x, layer_y
    };
    struct NewInstance {
        Instance* inst;
        int32_t code, preCreate;
    };

    explicit UILayers(Runner& rt);
    ~UILayers();

    // ---- panels
    FlexNode* create(int32_t id = 0);  // 0: a new one
    void fill(FlexNode* n, const Value& description);  // a struct, or JSON text
    void destroy(FlexNode* n, bool recursive);
    FlexNode* nodeOf(const Value& v) const;  // null when it isn't one
    static FlexNode* of(YGNodeConstRef yg) { return yg ? static_cast<FlexNode*>(YGNodeGetContext(yg)) : nullptr; }
    void insertChild(FlexNode* parent, FlexNode* child, int index);
    void setMeasure(FlexNode* n, const Value& function, Instance* self);
    void setShown(FlexNode* n, bool shown);  // with everything in it
    void calculate(FlexNode* n, float width, float height, int direction, bool allAgain);
    Value describe(FlexNode* n);  // flexpanel_node_get_struct
    YGConfigRef config = nullptr;

    // ---- UI layers. They are made in the first room and go from room to room.
    void start(std::vector<NewInstance>& created);
    void leaveRoom();   // takes them out of the room
    void enterRoom();   // and puts them in the next one
    void reset();       // the game restarts
    void layOut(int space, double width, double height);  // before their space is drawn
    void layOutNow(UILayer& L);                           // at the size it would be drawn
    void setVisible(Layer& L, bool visible);
    UILayer* byName(const std::string& name);
    UILayer* byLayer(int32_t id);
    FlexItem* itemOf(const LayerElement& e);
    bool laidOut = false;  // before that everything is at 0, 0: no mouse events
    std::vector<UILayer> layers;

private:
    friend class SaveState;
    void apply(FlexNode* n, const std::string& key, const Value& v, Value& items, bool& hide);
    void fromRoomEditor(FlexNode* n, const UINode& d, double& order);
    void addItems(FlexNode* n, const Value& list);
    void createItems(FlexNode* n, int32_t layer, std::vector<NewInstance>* created);
    void createItem(FlexItem& it, int32_t layer, std::vector<NewInstance>* created);
    void prepare(FlexNode* n);
    void place(FlexNode* n, const Rect& outer, Rect clip, bool clipped);
    void placeItem(FlexItem& it, const Rect& in, const Rect& clip, bool clipped);
    YGSize measureItem(FlexNode* n, FlexItem& it, float maxW, float maxH);
    void layOut(UILayer& L, double width, double height);
    static YGSize measurePanel(YGNodeConstRef node, float w, YGMeasureMode wm, float h, YGMeasureMode hm);
    static YGSize measureCallback(YGNodeConstRef node, float w, YGMeasureMode wm, float h, YGMeasureMode hm);

    Runner& rt_;
    std::unordered_set<FlexNode*> nodes_;
    std::unordered_map<int32_t, FlexNode*> byId_;
    int32_t nextId_ = 1;
    bool started_ = false;
    std::vector<Layer> between_;  // the layers and their elements, from one room to the next
    std::vector<LayerElement> betweenElements_;
};

}  // namespace gm
