// Sequences (GMS 2.3+): playback of the sequence elements on layers. SequenceLib.cpp.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace gm {

class Runner;
struct Layer;
struct LayerElement;

struct SequenceStore {
    explicit SequenceStore(Runner& rt);
    ~SequenceStore();
    // A sequence element on a layer (layer_sequence_create and room asset layers); -1 if the
    // sequence doesn't exist.
    int32_t createElement(Layer& L, int32_t sequence, double x, double y);
    void setElementStart(int32_t element, double headPosition, double speedScale);  // room assets
    // Per step, right before the Step event (YoYo's UpdateInstancesForRoom): advances every
    // sequence in the room, moves the instances it controls, plays its audio and sends its
    // broadcast messages and moments; also runs the sequences' own step events.
    void update();
    void stepEvent(uint32_t subtype);  // sequence event_step_begin / event_step / event_step_end
    void draw(const Layer& L, const LayerElement& e);
    // The element is being removed (layer_sequence_destroy, its layer destroyed): runs the
    // destroy event and destroys the instances the sequence created.
    void elementRemoved(int32_t id);
    // Leaving a room: a non-persistent room's sequences go with it.
    void roomEnd(bool persistent);

    // For game_save: how far an element has played, and the instances its tracks control.
    struct Playback {
        double head = 0, lastHead = 0, dir = 1, speedScale = 1, volume = 1;
        bool paused = false, finished = false, hasPlayed = false;
        struct Controlled {
            uint64_t track = 0;
            int32_t instance = -1;
            bool owned = true;
        };
        std::vector<Controlled> instances;
    };
    Playback playback(int32_t element) const;
    void restore(int32_t element, int32_t sequence, const Playback& p);

    struct Impl;
    std::unique_ptr<Impl> impl;
};

}  // namespace gm
