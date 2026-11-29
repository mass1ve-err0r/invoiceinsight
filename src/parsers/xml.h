//
// Created by Saadat Baig on 28.11.26.
//
#pragma once

#include "../intrinsics/semantic_model_registry.h"
#include "../xml/xml_document.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace InvoiceInsight
{
    struct ExtractedValue;

    struct ExtractedQualifier {
        std::string id;
        std::string name;
        std::vector<ExtractedValue> values;
        std::string cardinality;
        std::string type;
        std::string baseCardinality;
        bool profileField = false;
        bool scoped = false;
    };

    struct ExtractedValue {
        std::string value;
        long line;
        std::vector<ExtractedQualifier> qualifiers;
    };

    struct ExtractedTerm {
        std::string name;
        std::string cardinality;
        std::string type;
        std::vector<ExtractedValue> values;
        std::string baseCardinality;
        bool profileField = false;
        bool scoped = false;
        std::vector<ExtractedQualifier> absentQualifiers;
        bool technical = false;
    };

    struct ExtractedGroup {
        std::string name;
        std::string cardinality;
        long line;
        std::map<std::string, ExtractedTerm> terms;
        std::map<std::string, std::vector<ExtractedGroup>> groups;
        std::string baseCardinality;
        bool profileField = false;
        bool scoped = false;
        bool structural = false;
    };

    struct UnassignedMatch {
        std::string id;
        std::string name;
        std::string reason;
        ExtractedValue match;
    };

    struct ExtractionResult {
        std::string syntax;
        std::map<std::string, ExtractedTerm> terms;
        std::map<std::string, std::vector<ExtractedGroup>> groups;
        std::vector<UnassignedMatch> unassigned;
        bool hasProfileFields = false;
        std::string resolvedProfile;
    };

    class InvoiceExtractor final {
    public:
        explicit InvoiceExtractor(const SemanticModelRegistry &registry, std::string_view overrideResource = {}, const SemanticModelRegistry *extension = nullptr);

        InvoiceExtractor(const SemanticModelRegistry &&) = delete;

        [[nodiscard]] ExtractionResult extract(XmlDocument &document, std::string_view syntax) const;

    private:
        const SemanticModelRegistry &registry;
        std::string overrideResource;
        const SemanticModelRegistry *extension;
    };

}
