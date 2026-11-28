//
// Created by Saadat Baig on 28.11.26.
//
#include "extractor.h"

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
            Extraction(const SemanticModelRegistry &registry, XmlDocument &document, std::string_view syntax)
                : registry(registry), document(document), syntax(syntax) {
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

                return {std::string(syntax), std::move(header.terms), std::move(header.groups), std::move(unassigned)};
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
                        scope.group->terms.emplace(term->id, ExtractedTerm{term->name, term->cardinality, term->type.value_or(""), {}});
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
                            continue;
                        }

                        auto &instances = scopes[i].group->groups[group->id];
                        instances.reserve(children[i].size());

                        for (const auto *node : children[i]) {
                            instances.push_back({group->name, group->cardinality, node->lineNumber(), {}, {}});
                            next.push_back({node, &instances.back()});
                        }
                    }

                    // Even an absent parent may have matched child values in malformed XML.
                    extractChildren(group->id, next);
                }
            }

            const SemanticModelRegistry &registry;
            XmlDocument &document;
            std::string_view syntax;
            std::unordered_map<std::string_view, std::string> valueExpressions;
            std::unordered_map<std::string_view, std::vector<QualifierBinding>> qualifierBindings;
            std::unordered_map<std::string_view, std::unordered_set<const void *>> assignedQualifiers;
            std::vector<UnassignedMatch> unassigned;
        };
    }

    InvoiceExtractor::InvoiceExtractor(const SemanticModelRegistry &registry) noexcept : registry(registry) {
    }

    ExtractionResult InvoiceExtractor::extract(XmlDocument &document, std::string_view syntax) const {
        return Extraction(registry, document, syntax).run();
    }

}
