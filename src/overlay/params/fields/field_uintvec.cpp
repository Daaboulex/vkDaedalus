#include "../field_editor.hpp"
#include "overlay/widgets.hpp"
#include "imgui.h"

namespace vkBasalt
{
    class UintVecFieldEditor : public FieldEditor
    {
    public:
        bool render(EffectParam& param) override
        {
            auto& p = static_cast<UintVecParam&>(param);
            bool changed = false;

            if (ui::parameterSlider(p.label.c_str(), ImGuiDataType_U32, p.value, static_cast<int>(p.componentCount), &p.minValue[0], &p.maxValue[0], formatWithUnits("%u", p.units).c_str()))
            {
                if (p.step > 0.0f)
                {
                    uint32_t step = static_cast<uint32_t>(p.step);
                    if (step > 0)
                    {
                        for (uint32_t i = 0; i < p.componentCount; i++)
                            p.value[i] = (p.value[i] / step) * step;
                    }
                }
                changed = true;
            }

            return changed;
        }

        bool hasSlider(const EffectParam&) const override
        {
            return true;
        }

        void resetToDefault(EffectParam& param) override
        {
            param.resetToDefault();
        }
    };

    REGISTER_FIELD_EDITOR(ParamType::UintVec, UintVecFieldEditor)

}
