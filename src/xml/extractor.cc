//
// Created by Saadat Baig on 28.11.26.
//
#include "extractor.h"

#include <resources.hpp>
#include <simdjson.h>
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>


namespace InvoiceInsight
{
    namespace {
        using Definition = SemanticModelRegistry::Definition;
        using Bindings = SemanticModelRegistry::Bindings;
        using Node = XmlDocument::Node;

        const std::string *binding(const Bindings &bindings, std::string_view syntax) {
            const auto it = bindings.find(syntax);
            return it == bindings.end() ? nullptr : &it->second;
        }

        // The registries address auxiliary values as (primary XPath)[$occurrence].
        // Evaluate against that exact matched node instead of rescanning the document.
        std::string contextualize(std::string expression, const std::string &primary) {
            const auto selector = "(" + primary + ")[$occurrence]";
            std::size_t position = 0;

            while ((position = expression.find(selector, position)) != std::string::npos) {
                expression.replace(position, selector.size(), ".");
                ++position;
            }

            if (expression.find("$occurrence") != std::string::npos) {
                throw std::runtime_error("Unsupported auxiliary XPath: " + expression);
            }

            return expression;
        }

        // A private effective model: never mutate the shared base registry.
        class EffectiveModel {
        public:
            explicit EffectiveModel(const SemanticModelRegistry &base, std::string_view resource = {}, std::string_view syntax = {})
                : terms(base.getBusinessTerms()), groups(base.getBusinessGroups()) {
                if (resource.empty()) {
                    return;
                }
                const auto content = Resources::find(resource);
                if (!content) {
                    throw std::runtime_error("Missing profile resource: " + std::string(resource));
                }
                simdjson::dom::parser parser;
                const auto root = parser.parse(content->data(), content->size(), true).value().get_object().value();
                bool supported = false;
                for (auto item : root["supportedSyntaxes"].get_array().value()) {
                    if (item.get_string().value() == syntax) {
                        supported = true;
                    }
                }
                if (!supported) {
                    throw std::invalid_argument("Selected profile does not support syntax: " + std::string(syntax));
                }
                const auto patches = root["overrides"].get_object().value();
                apply(terms, patches["terms"].get_object().value());
                apply(groups, patches["groups"].get_object().value());
                // Reject invalid parent changes and cycles before traversal.
                for (const auto &group : groups) {
                    std::unordered_set<std::string_view> visited{group.id};
                    for (auto parent = group.parent; parent;) {
                        const auto *owner = getBusinessGroup(*parent);
                        if (!owner || !visited.insert(owner->id).second) {
                            throw std::invalid_argument("Invalid group hierarchy: " + group.id);
                        }
                        parent = owner->parent;
                    }
                }
                for (const auto &term : terms) {
                    if (term.parent && !getBusinessGroup(*term.parent)) {
                        throw std::invalid_argument("Unknown term parent: " + term.id);
                    }
                    std::unordered_set<std::string_view> visited{term.id};
                    for (auto qualified = term.qualifies; qualified;) {
                        const auto *owner = getBusinessTerm(*qualified);
                        if (!owner || !visited.insert(owner->id).second) {
                            throw std::invalid_argument("Invalid qualifier hierarchy: " + term.id);
                        }
                        qualified = owner->qualifies;
                    }
                }
            }

            const std::vector<Definition> &getBusinessTerms() const { return terms; }
            const Definition *getBusinessTerm(std::string_view id) const { return find(terms, id); }
            const Definition *getBusinessGroup(std::string_view id) const { return find(groups, id); }
            std::vector<const Definition *> getChildTerms(std::optional<std::string_view> parent) const { return children(terms, parent); }
            std::vector<const Definition *> getChildGroups(std::optional<std::string_view> parent) const { return children(groups, parent); }
            bool getBinding(std::string_view id, std::string_view syntax) const {
                const auto *definition = getBusinessTerm(id);
                return definition && binding(definition->bindings, syntax);
            }
            std::string baseCardinality(std::string_view id) const {
                const auto it = originals.find(id);
                return it == originals.end() ? std::string{} : it->second;
            }

        private:
            static const Definition *find(const std::vector<Definition> &definitions, std::string_view id) {
                const auto it = std::find_if(definitions.begin(), definitions.end(), [id](const Definition &d) { return d.id == id; });
                return it == definitions.end() ? nullptr : &*it;
            }
            static std::vector<const Definition *> children(const std::vector<Definition> &definitions, std::optional<std::string_view> parent) {
                std::vector<const Definition *> result;
                for (const auto &d : definitions) {
                    if ((!parent && !d.parent) || (parent && d.parent && *parent == *d.parent)) {
                        result.push_back(&d);
                    }
                }
                return result;
            }
            static std::optional<std::string> optionalString(simdjson::dom::element value) {
                return value.is_null() ? std::nullopt : std::optional<std::string>{std::string(value.get_string().value())};
            }
            static void patchBindings(Bindings &target, simdjson::dom::element value) {
                for (auto entry : value.get_object().value()) {
                    if (entry.value.is_null()) {
                        target.erase(std::string(entry.key));
                    } else {
                        target.insert_or_assign(std::string(entry.key), std::string(entry.value.get_string().value()));
                    }
                }
            }
            void apply(std::vector<Definition> &definitions, simdjson::dom::object patches) {
                for (auto entry : patches) {
                    const auto it = std::find_if(definitions.begin(), definitions.end(), [&entry](const Definition &d) { return d.id == entry.key; });
                    if (it == definitions.end()) {
                        throw std::invalid_argument("Override references unknown definition: " + std::string(entry.key));
                    }
                    originals.emplace(it->id, it->cardinality);
                    for (auto field : entry.value.get_object().value()) {
                        if (field.key == "name") {
                            it->name = field.value.get_string().value();
                        } else if (field.key == "cardinality") {
                            it->cardinality = field.value.get_string().value();
                        } else if (field.key == "parent") {
                            it->parent = optionalString(field.value);
                        } else if (field.key == "type") {
                            it->type = optionalString(field.value);
                        } else if (field.key == "qualifies") {
                            it->qualifies = optionalString(field.value);
                        } else if (field.key == "bindings") {
                            patchBindings(it->bindings, field.value);
                        } else if (field.key == "valueBindings") {
                            patchBindings(it->valueBindings, field.value);
                        } else if (field.key == "relativeBindings") {
                            patchBindings(it->relativeBindings, field.value);
                        } else if (field.key != "rule") {
                            throw std::invalid_argument("Unknown override property: " + std::string(field.key));
                        }
                    }
                }
            }
            std::vector<Definition> terms;
            std::vector<Definition> groups;
            std::map<std::string, std::string, std::less<>> originals;
        };

        struct Scope {
            const Node *node;
            ExtractedGroup *group;
        };

        using ScopeIndex = std::unordered_map<const void *, std::size_t>;

        std::optional<std::size_t> findScope(const Node &node, const ScopeIndex &index, std::size_t ambiguous) {
            for (auto current = std::optional<Node>{node}; current; current = current->parent()) {
                const auto it = index.find(current->identity());

                if (it != index.end()) {
                    if (it->second == ambiguous) {
                        return std::nullopt;
                    }

                    return it->second;
                }
            }

            return std::nullopt;
        }

        // These semantic groups have terms in sibling XML branches in the core bindings.
        bool usesSiblingScope(std::string_view term, std::string_view syntax) {
            if (syntax.starts_with("ubl-")) {
                return term == "BT-110" || term == "BT-111";
            }

            if (syntax.starts_with("cii-")) {
                return term == "BT-86" || term == "BT-196";
            }

            return false;
        }

        struct QualifierBinding {
            const Definition *definition;
            std::string xpath;
        };

        class Extraction {
        public:
            Extraction(const EffectiveModel &registry, XmlDocument &document, std::string_view syntax, Extraction *profile = nullptr)
                : registry(registry), document(document), syntax(syntax), profile(profile) {
                for (const auto &term : registry.getBusinessTerms()) {
                    const auto *primary = binding(term.bindings, syntax);

                    if (!primary) {
                        continue;
                    }

                    if (const auto *value = binding(term.valueBindings, syntax)) {
                        valueExpressions.emplace(term.id, contextualize(*value, *primary));
                    }

                    if (!term.qualifies) {
                        continue;
                    }

                    const auto *parent = registry.getBusinessTerm(*term.qualifies);
                    const auto *relative = binding(term.relativeBindings, syntax);
                    const auto *parentXPath = parent ? binding(parent->bindings, syntax) : nullptr;

                    if (relative && parentXPath) {
                        qualifierBindings[parent->id].push_back({&term, contextualize(*relative, *parentXPath)});
                    }
                }
            }

            ExtractionResult run() {
                if (!registry.getBinding("BT-1", syntax)) {
                    throw std::invalid_argument("Unsupported syntax for semantic model: " + std::string(syntax));
                }

                const auto root = document.root();
                ExtractedGroup header{.line = root.lineNumber()};
                extractChildren(std::nullopt, {{&root, &header}});

                // Report qualifier nodes whose owning term did not exist or did not match.
                for (const auto &term : registry.getBusinessTerms()) {
                    if (!term.qualifies) {
                        continue;
                    }

                    const auto *xpath = binding(term.bindings, syntax);

                    if (!xpath) {
                        continue;
                    }

                    const auto assigned = assignedQualifiers.find(term.id);

                    for (const auto &node : document.selectNodes(*xpath)) {
                        if (assigned == assignedQualifiers.end() || !assigned->second.contains(node.identity())) {
                            unassigned.push_back({term.id, term.name, "No matching qualified term", {node.value(), node.lineNumber(), {}}});
                        }
                    }
                }

                return {std::string(syntax), std::move(header.terms), std::move(header.groups), std::move(unassigned), profile != nullptr};
            }

        private:
            ExtractedValue readValue(const Definition &term, const Node &node) {
                const auto expression = valueExpressions.find(term.id);
                ExtractedValue value{
                    .value = expression == valueExpressions.end() ? node.value() : document.evaluateString(expression->second, &node),
                    .line = node.lineNumber(),
                    .qualifiers = {}
                };

                const auto qualifiers = qualifierBindings.find(term.id);

                if (qualifiers == qualifierBindings.end()) {
                    return value;
                }

                for (const auto &qualifier : qualifiers->second) {
                    auto nodes = document.selectNodes(qualifier.xpath, &node);

                    if (nodes.empty()) {
                        continue;
                    }

                    ExtractedQualifier extracted{qualifier.definition->id, qualifier.definition->name, {}};
                    extracted.values.reserve(nodes.size());

                    for (const auto &match : nodes) {
                        assignedQualifiers[qualifier.definition->id].insert(match.identity());
                        extracted.values.push_back(readValue(*qualifier.definition, match));
                    }

                    value.qualifiers.push_back(std::move(extracted));
                }

                return value;
            }

            // Extension bindings are relative to the owning XML node. A missing group
            // is represented by line 0, not a synthetic XML node.
            void extractProfileChildren(std::optional<std::string_view> parent, const Node *node, ExtractedGroup &content) {
                for (const auto *term : registry.getChildTerms(parent)) {
                    const auto *xpath = binding(term->bindings, syntax);

                    if (!xpath || term->qualifies) {
                        continue;
                    }

                    ExtractedTerm extracted{term->name, term->cardinality, term->type.value_or(""), {}, {}, true};

                    if (node) {
                        for (const auto &match : document.selectNodes(*xpath, node)) {
                            extracted.values.push_back(readValue(*term, match));
                        }
                    }

                    if (!content.terms.emplace(term->id, std::move(extracted)).second) {
                        throw std::runtime_error("Extension term collides with existing scope: " + term->id);
                    }
                }

                auto groups = registry.getChildGroups(parent);

                // BG-DEX-01 repeats recursively. Only real sublines can have a
                // recursive child slot; absent groups must not recurse forever.
                if (node && parent && *parent == "BG-DEX-01") {
                    if (const auto *subline = registry.getBusinessGroup("BG-DEX-01")) {
                        groups.push_back(subline);
                    }
                }

                for (const auto *group : groups) {
                    const auto *xpath = binding(group->bindings, syntax);

                    if (!xpath) {
                        continue;
                    }

                    std::vector<Node> nodes;

                    if (node) {
                        nodes = document.selectNodes(*xpath, node);
                    }

                    auto [slot, inserted] = content.groups.try_emplace(group->id);
                    if (!inserted) {
                        throw std::runtime_error("Extension group collides with existing scope: " + group->id);
                    }
                    auto &instances = slot->second;

                    if (nodes.empty()) {
                        instances.push_back({group->name, group->cardinality, 0, {}, {}, {}, true});
                        extractProfileChildren(group->id, nullptr, instances.back());
                        continue;
                    }

                    instances.reserve(nodes.size());

                    for (const auto &match : nodes) {
                        instances.push_back({group->name, group->cardinality, match.lineNumber(), {}, {}, {}, true});
                        extractProfileChildren(group->id, &match, instances.back());
                    }
                }
            }

            // Called once per group definition, with all of its instances in the document.
            void extractChildren(std::optional<std::string_view> parent, const std::vector<Scope> &scopes) {
                ScopeIndex direct;
                ScopeIndex siblings;
                direct.reserve(scopes.size());

                for (std::size_t i = 0; i < scopes.size(); ++i) {
                    const auto [it, inserted] = direct.emplace(scopes[i].node->identity(), i);

                    if (!inserted) {
                        it->second = scopes.size();
                    }

                    if (parent && (*parent == "BG-17" || *parent == "BG-22" || *parent == "BG-31")) {
                        if (auto xmlParent = scopes[i].node->parent()) {
                            const auto [entry, unique] = siblings.emplace(xmlParent->identity(), i);

                            if (!unique) {
                                entry->second = scopes.size();
                            }
                        }
                    }
                }

                for (const auto *term : registry.getChildTerms(parent)) {
                    const auto *xpath = binding(term->bindings, syntax);

                    if (!xpath || term->qualifies) {
                        continue;
                    }

                    for (const auto &scope : scopes) {
                        scope.group->terms.emplace(term->id, ExtractedTerm{term->name, term->cardinality, term->type.value_or(""), {}, registry.baseCardinality(term->id)});
                    }

                    for (const auto &node : document.selectNodes(*xpath)) {
                        auto owner = findScope(node, direct, scopes.size());

                        if (!owner && usesSiblingScope(term->id, syntax)) {
                            owner = findScope(node, siblings, scopes.size());
                        }

                        auto value = readValue(*term, node);

                        if (!owner) {
                            unassigned.push_back({term->id, term->name, "No unambiguous semantic parent instance", std::move(value)});
                            continue;
                        }

                        scopes[*owner].group->terms.at(term->id).values.push_back(std::move(value));
                    }
                }

                for (const auto *group : registry.getChildGroups(parent)) {
                    const auto *xpath = binding(group->bindings, syntax);
                    std::vector<Node> nodes;

                    if (xpath) {
                        nodes = document.selectNodes(*xpath);
                    }

                    std::vector<std::vector<const Node *>> children(scopes.size());

                    for (const auto &node : nodes) {
                        const auto owner = findScope(node, direct, scopes.size());

                        if (!owner) {
                            unassigned.push_back({group->id, group->name, "No unambiguous semantic parent instance", {"", node.lineNumber(), {}}});
                            continue;
                        }

                        children[*owner].push_back(&node);
                    }

                    std::vector<Scope> next;
                    next.reserve(nodes.size());

                    for (std::size_t i = 0; i < scopes.size(); ++i) {
                        if (children[i].empty()) {
                            if (xpath) {
                                auto &missing = scopes[i].group->groups[group->id];
                                missing.push_back({group->name, group->cardinality, 0, {}, {}, registry.baseCardinality(group->id)});
                                for (const auto *term : registry.getChildTerms(group->id)) {
                                    if (!term->qualifies && binding(term->bindings, syntax)) {
                                        missing.back().terms.emplace(term->id, ExtractedTerm{term->name, term->cardinality, term->type.value_or(""), {}, registry.baseCardinality(term->id)});
                                    }
                                }
                            }
                            continue;
                        }

                        auto &instances = scopes[i].group->groups[group->id];
                        instances.reserve(children[i].size());

                        for (const auto *node : children[i]) {
                            instances.push_back({group->name, group->cardinality, node->lineNumber(), {}, {}, registry.baseCardinality(group->id)});
                            next.push_back({node, &instances.back()});
                        }
                    }

                    // Even an absent parent may have matched child values in malformed XML.
                    extractChildren(group->id, next);
                }

                if (profile) {
                    for (const auto &scope : scopes) {
                        profile->extractProfileChildren(parent, scope.node, *scope.group);
                    }
                }
            }

            const EffectiveModel &registry;
            XmlDocument &document;
            std::string_view syntax;
            Extraction *profile;
            std::unordered_map<std::string_view, std::string> valueExpressions;
            std::unordered_map<std::string_view, std::vector<QualifierBinding>> qualifierBindings;
            std::unordered_map<std::string_view, std::unordered_set<const void *>> assignedQualifiers;
            std::vector<UnassignedMatch> unassigned;
        };
    }

    InvoiceExtractor::InvoiceExtractor(const SemanticModelRegistry &registry, std::string_view overrideResource, const SemanticModelRegistry *extension)
        : registry(registry), overrideResource(overrideResource), extension(extension) {
    }

    ExtractionResult InvoiceExtractor::extract(XmlDocument &document, std::string_view syntax) const {
        const EffectiveModel effective(registry, overrideResource, syntax);
        if (extension) {
            const EffectiveModel extensionModel(*extension);
            Extraction scopedExtension(extensionModel, document, syntax);
            return Extraction(effective, document, syntax, &scopedExtension).run();
        }
        return Extraction(effective, document, syntax).run();
    }

}
