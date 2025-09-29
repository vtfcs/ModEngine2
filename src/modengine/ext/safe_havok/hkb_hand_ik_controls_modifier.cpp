#include <cstdint>

#include "hkb_hand_ik_controls_modifier.h"


namespace modengine::ext {

namespace detail {

struct alignas(16) hkVector4 {
    float x, y, z, w;
};

template <typename T>
struct hkArray {
    T* m_data;
    int32_t m_size;
    int32_t m_capacityAndFlags;

    const T* begin() const { return m_data; }
    const T* end() const { return m_data + m_size; }

    T* begin() { return m_data; }
    T* end() { return m_data + m_size; }

    auto size() const { return m_size; }
};

struct hkbGeneratorOutput {

    struct TrackMasterHeader {
        int32_t m_numBytes;
        int32_t m_numTracks;
    };

    struct TrackHeader {
        void* unk_;
        int16_t m_capacity;
        int16_t m_numData;
        int32_t m_dataOffset;
        int16_t m_elementSizeBytes;
        int16_t unk1_;
        float m_onFraction;
        int8_t m_flags;
        int8_t m_type;
    };

    struct Tracks {
        TrackMasterHeader m_masterHeader;
        TrackHeader m_trackHeaders[1]; // flexible array
    };

    Tracks* m_tracks;
    bool m_deleteTracks;
};

struct hkbHandIkControlData {
    hkVector4 m_targetPosition;
    hkVector4 m_targetRotation;
    hkVector4 m_targetNormal;
    void* m_targetHandle;
    float m_transformOnFraction;
    float m_normalOnFraction;
    float m_fadeInDuraiton;
    float m_fadeOutDuration;
    float m_extrapolationTimeStep;
    float m_handleChangeSpeed;
    int8_t m_handleChangeMode;
    bool m_fixUp;
};

struct hkbHandIkControlsModifier {
    struct Hand {
        hkbHandIkControlData m_controlData;
        int32_t m_handIndex;
        bool m_enable;
    };

    int64_t base_class_data_[11]; // stuff from base class hkbModifier
    hkArray<Hand> m_hands;
};

void hkbHandIkControlsModifierUtils::modifyInternal(hkbHandIkControlsModifier& mod, hkbGeneratorOutput& inOut) {
    const auto tracksData = inOut.m_tracks;
    const auto& masterHeader = tracksData->m_masterHeader;
    const auto trackHeaders = &tracksData->m_trackHeaders[0];
    if (mod.m_hands.size() > 0) {
        for (const auto& hand : mod.m_hands) {
            auto trackHeaderIdx = hand.m_handIndex + 6;
            if (hand.m_enable
              && (trackHeaderIdx > -1 && trackHeaderIdx < masterHeader.m_numTracks) // added >= 0 check compared to original
              && (~trackHeaders[trackHeaderIdx].m_flags & 0x10)) {
                const auto p = reinterpret_cast<uintptr_t>(tracksData) + trackHeaders[trackHeaderIdx].m_dataOffset;
                const auto data = reinterpret_cast<hkbHandIkControlData*>(p);
                *data = hand.m_controlData;
                if (hand.m_controlData.m_transformOnFraction == 0.0f)
                    data->m_targetPosition = { 0.0f, 0.0f, 0.0f, 0.0f };
                else
                    data->m_targetPosition.w = 1.0f;
                trackHeaders[trackHeaderIdx].m_onFraction = 1.0f;
            }
        }
    }
}

}
}

