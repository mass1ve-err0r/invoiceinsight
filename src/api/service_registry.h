//
// Created by Saadat Baig on 25.11.26.
//
#pragma once

#include <saucer/smartview.hpp>
#include <saucer/modules/desktop.hpp>

#include "../intrinsics/semantic_model_registry.h"


namespace InvoiceInsight {
    class ServiceRegistry {
    public:
        explicit ServiceRegistry(saucer::application *app);
        void bind(saucer::smartview &webview);

    private:
        saucer::modules::desktop desktop;
        SemanticModelRegistry en16931_2017{"models/en16931-2017.json"};
        SemanticModelRegistry en16931_2026{"models/en16931-2026.json"};
    };
}