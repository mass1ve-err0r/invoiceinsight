#pragma once

#include "xml.h"


namespace InvoiceInsight
{
    class FacturXExtractor {
    public:
        [[nodiscard]] static std::string detectProfile(XmlDocument &document);
        [[nodiscard]] static ExtractionResult extract(XmlDocument &document, std::string_view profile);
    };

}
