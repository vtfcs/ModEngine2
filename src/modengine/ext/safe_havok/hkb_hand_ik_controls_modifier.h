#pragma once


namespace modengine::ext {

namespace detail {

    struct hkbHandIkControlsModifier;
    struct hkbGeneratorOutput;

    class hkbHandIkControlsModifierUtils {
    public:
        static void modifyInternal(hkbHandIkControlsModifier& mod, hkbGeneratorOutput& inOut);
    };
}

}

