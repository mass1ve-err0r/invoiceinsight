//
// Created by Saadat Baig on 26.11.26.
//
#pragma once

#include <simdjson.h>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace InvoiceInsight {
    class SemanticModelRegistry final {
    public:
        using Bindings = std::map<std::string, std::string, std::less<>>;

        struct Definition {
            std::string id;
            std::string name;
            std::optional<std::string> parent;
            std::string cardinality;
            std::optional<std::string> type;
            Bindings bindings;
            Bindings valueBindings;
            Bindings relativeBindings;
            std::optional<std::string> qualifies;
        };

        explicit SemanticModelRegistry(std::string_view filename);

        SemanticModelRegistry(const SemanticModelRegistry &) = delete;
        SemanticModelRegistry &operator=(const SemanticModelRegistry &) = delete;
        SemanticModelRegistry(SemanticModelRegistry &&) = delete;
        SemanticModelRegistry &operator=(SemanticModelRegistry &&) = delete;

        // References, pointers and string views remain valid for the registry lifetime.
        [[nodiscard]] const std::vector<Definition> &getBusinessTerms() const noexcept;
        [[nodiscard]] const std::vector<Definition> &getBusinessGroups() const noexcept;

        [[nodiscard]] const Definition *getBusinessTerm(std::string_view id) const noexcept;
        [[nodiscard]] const Definition *getBusinessGroup(std::string_view id) const noexcept;

        // No parent selects definitions at the semantic document root.
        [[nodiscard]] std::vector<const Definition *> getChildTerms(std::optional<std::string_view> parent = std::nullopt) const;
        [[nodiscard]] std::vector<const Definition *> getChildGroups(std::optional<std::string_view> parent = std::nullopt) const;

        [[nodiscard]] std::optional<std::string_view> getBinding(std::string_view id, std::string_view syntax) const;

        [[nodiscard]] bool hasBusinessTerm(std::string_view id) const noexcept;
        [[nodiscard]] bool hasBusinessGroup(std::string_view id) const noexcept;

    private:
        std::vector<Definition> terms;
        std::vector<Definition> groups;
    };
}
