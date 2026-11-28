//
// Created by Saadat Baig on 28.11.26.
//
#pragma once

#include <saucer/smartview.hpp>
#include <saucer/modules/desktop.hpp>

#include "../../intrinsics/semantic_model_registry.h"


namespace InvoiceInsight {
    void bindInvoiceInspection(saucer::smartview &webview, saucer::modules::desktop &desktop,
                               const SemanticModelRegistry &en16931_2017, const SemanticModelRegistry &en16931_2026);
}
