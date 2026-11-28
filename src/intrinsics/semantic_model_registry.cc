//
// Created by Saadat Baig on 26.11.26.
//
#include "semantic_model_registry.h"

#include <resources.hpp>
#include <algorithm>
#include <stdexcept>


namespace InvoiceInsight
{
    namespace {
        using Definition = SemanticModelRegistry::Definition;
        using Bindings = SemanticModelRegistry::Bindings;

        std::optional<simdjson::dom::element> lookup(simdjson::dom::object object, std::string_view key) {
            auto result = object[key];

            if (result.error() == simdjson::NO_SUCH_FIELD) {
                return std::nullopt;
            }

            return result.value();
        }

        std::optional<std::string> optionalString(simdjson::dom::object object, std::string_view key) {
            const auto value = lookup(object, key);

            if (!value || value->is_null()) {
                return std::nullopt;
            }

            return std::string(value->get_string().value());
        }

        Bindings readBindings(simdjson::dom::object object, std::string_view key) {
            const auto value = lookup(object, key);
            Bindings bindings;

            if (value) {
                for (const auto entry : value->get_object().value()) {
                    bindings.emplace(entry.key, entry.value.get_string().value());
                }
            }

            return bindings;
        }

        Definition readDefinition(std::string_view id, simdjson::dom::element element) {
            const auto object = element.get_object().value();

            return {
                .id = std::string(id),
                .name = std::string(object["name"].get_string().value()),
                .parent = optionalString(object, "parent"),
                .cardinality = std::string(object["cardinality"].get_string().value()),
                .type = optionalString(object, "type"),
                .bindings = readBindings(object, "bindings"),
                .valueBindings = readBindings(object, "valueBindings"),
                .relativeBindings = readBindings(object, "relativeBindings"),
                .qualifies = optionalString(object, "qualifies")
            };
        }

        const Definition *findDefinition(const std::vector<Definition> &definitions, std::string_view id) noexcept {
            const auto it = std::find_if(definitions.begin(), definitions.end(), [id](const Definition &definition) {
                return definition.id == id;
            });

            return it == definitions.end() ? nullptr : &*it;
        }

        std::vector<Definition> readDefinitions(simdjson::dom::object object) {
            std::vector<Definition> result;
            result.reserve(object.size());

            for (const auto entry : object) {
                result.push_back(readDefinition(entry.key, entry.value));
            }

            return result;
        }

        std::vector<const Definition *> children(const std::vector<Definition> &definitions, std::optional<std::string_view> parent) {
            std::vector<const Definition *> result;

            for (const auto &definition : definitions) {
                if ((!parent && !definition.parent) ||
                    (parent && definition.parent && *definition.parent == *parent)) {
                    result.push_back(&definition);
                    }
            }

            return result;
        }
    }

    SemanticModelRegistry::SemanticModelRegistry(std::string_view filename) {
        const auto content = Resources::find(filename);

        if (!content.has_value()) {
            throw std::runtime_error("Semantic model resource not found: " + std::string(filename));
        }

        simdjson::dom::parser parser;
        simdjson::dom::element root;
        const auto error = parser.parse(content->data(), content->size(), true).get(root);

        if (error != simdjson::SUCCESS) {
            throw std::runtime_error("Unable to parse semantic model '" + std::string(filename) + "': " + simdjson::error_message(error));
        }

        if (!root.is_object()) {
            throw std::runtime_error("Semantic model must contain a JSON object: " + std::string(filename));
        }

        simdjson::dom::object termDefinitions;
        simdjson::dom::object groupDefinitions;

        if (root["terms"].get_object().get(termDefinitions) != simdjson::SUCCESS ||
            root["groups"].get_object().get(groupDefinitions) != simdjson::SUCCESS) {
            throw std::runtime_error("Semantic model must contain 'terms' and 'groups' objects: " + std::string(filename));
            }

        terms = readDefinitions(termDefinitions);
        groups = readDefinitions(groupDefinitions);
    }

    const std::vector<SemanticModelRegistry::Definition> &SemanticModelRegistry::getBusinessTerms() const noexcept {
        return terms;
    }

    const std::vector<SemanticModelRegistry::Definition> &SemanticModelRegistry::getBusinessGroups() const noexcept {
        return groups;
    }

    const SemanticModelRegistry::Definition *SemanticModelRegistry::getBusinessTerm(std::string_view id) const noexcept {
        return findDefinition(terms, id);
    }

    const SemanticModelRegistry::Definition *SemanticModelRegistry::getBusinessGroup(std::string_view id) const noexcept {
        return findDefinition(groups, id);
    }

    std::vector<const SemanticModelRegistry::Definition *> SemanticModelRegistry::getChildTerms(std::optional<std::string_view> parent) const {
        return children(terms, parent);
    }

    std::vector<const SemanticModelRegistry::Definition *> SemanticModelRegistry::getChildGroups(std::optional<std::string_view> parent) const {
        return children(groups, parent);
    }

    std::optional<std::string_view> SemanticModelRegistry::getBinding(std::string_view id, std::string_view syntax) const {
        const auto *definition = getBusinessTerm(id);

        if (!definition) {
            definition = getBusinessGroup(id);
        }

        if (!definition) {
            return std::nullopt;
        }

        const auto it = definition->bindings.find(syntax);

        if (it == definition->bindings.end()) {
            return std::nullopt;
        }

        return std::string_view{it->second};
    }

    bool SemanticModelRegistry::hasBusinessTerm(std::string_view id) const noexcept {
        return getBusinessTerm(id) != nullptr;
    }

    bool SemanticModelRegistry::hasBusinessGroup(std::string_view id) const noexcept {
        return getBusinessGroup(id) != nullptr;
    }

}
