//
// Created by Saadat Baig on 29.11.26.
//
#include "facturx.h"

#include <resources.hpp>
#include <simdjson.h>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>


namespace InvoiceInsight
{
    namespace {
        constexpr std::string_view enId = "zugferd-2.5.2-en16931";
        constexpr std::string_view extendedId = "zugferd-2.5.2-extended";
        constexpr std::string_view automaticId = "zugferd-2.5.2";
        constexpr std::string_view ciiNamespace = "urn:un:unece:uncefact:data:standard:CrossIndustryInvoice:100";
        using Node = XmlDocument::Node;

        struct Field {
            std::string id;
            std::string name;
            std::string cardinality;
            std::string type;
            std::string baseCardinality;
            std::string xpath;
            std::string rawXPath;
            std::string kind;
            bool profileField = false;
            bool structural = false;
            bool technical = false;
            std::vector<Field> children;
        };

        struct Model {
            std::string identifier;
            std::string identifierXPath;
            std::vector<Field> fields;
        };

        std::string stringField(const simdjson::dom::object &object, const char *key) {
            return std::string(object[key].get_string().value());
        }

        Field loadField(const simdjson::dom::element &element) {
            const auto object = element.get_object().value();
            Field field;
            field.id = stringField(object, "id");
            field.name = stringField(object, "name");
            field.cardinality = stringField(object, "cardinality");
            field.type = stringField(object, "type");
            field.baseCardinality = stringField(object, "baseCardinality");
            field.xpath = stringField(object, "xpath");
            field.rawXPath = stringField(object, "rawXPath");
            field.kind = stringField(object, "kind");
            field.profileField = object["profileField"].get_bool().value();
            field.structural = object["structural"].get_bool().value();
            field.technical = field.kind == "term" && stringField(object, "sourceType") != "E";
            for (auto child : object["children"].get_array().value()) {
                field.children.push_back(loadField(child));
            }
            return field;
        }

        Model loadModel(std::string_view resource, std::string_view id) {
            const auto source = Resources::find(resource);
            if (!source) {
                throw std::runtime_error("Missing Factur-X profile resource: " + std::string(resource));
            }
            simdjson::dom::parser parser;
            const auto object = parser.parse(source->data(), source->size(), true).value().get_object().value();
            if (stringField(object, "id") != id || stringField(object, "release") != "2.5.2"
                || stringField(object, "facturXRelease") != "1.09.2" || stringField(object, "syntax") != "cii-d22b") {
                throw std::runtime_error("Incorrect Factur-X release resource");
                }
            Model model;
            model.identifier = stringField(object, "specificationIdentifier");
            model.identifierXPath = stringField(object, "identifierXPath");
            for (auto field : object["fields"].get_array().value()) {
                model.fields.push_back(loadField(field));
            }
            return model;
        }

        const Model &enModel() {
            static const auto model = loadModel("profiles/zugferd/2.5.2/en16931.json", enId);
            return model;
        }

        const Model &extendedModel() {
            static const auto model = loadModel("profiles/zugferd/2.5.2/extended.json", extendedId);
            return model;
        }

        ExtractedQualifier qualifier(const Field &field, XmlDocument &document, const Node *parent) {
            ExtractedQualifier result;
            result.id = field.id;
            result.name = field.name;
            result.cardinality = field.cardinality;
            result.type = field.type;
            result.baseCardinality = field.baseCardinality;
            result.profileField = field.profileField;
            result.scoped = true;
            if (parent) {
                for (const auto &match : document.selectNodes(field.xpath, parent)) {
                    result.values.push_back({match.value(), match.lineNumber(), {}});
                }
            }
            return result;
        }

        // Evaluate each mapping relative to its immediate XML scope. Distinct
        // semantic variants can share a physical path; never assign one node
        // to multiple variants or guess an unknown discriminator.
        class Extraction {
        public:
            explicit Extraction(XmlDocument &document) : document(document) {
            }

            void extract(const std::vector<Field> &fields, const Node *parent, ExtractedGroup &scope) {
                std::vector<std::vector<Node>> matches(fields.size());
                if (parent) {
                    for (std::size_t i = 0; i < fields.size(); ++i) {
                        matches[i] = document.selectNodes(fields[i].xpath, parent);
                    }
                    disambiguate(fields, parent, matches);
                }

                for (std::size_t i = 0; i < fields.size(); ++i) {
                    const auto &field = fields[i];
                    const auto &nodes = matches[i];
                    if (field.kind == "group") {
                        auto &instances = scope.groups[field.id];
                        if (nodes.empty()) {
                            instances.push_back(group(field, nullptr));
                        } else {
                            instances.reserve(nodes.size());
                            for (const auto &node : nodes) {
                                instances.push_back(group(field, &node));
                            }
                        }
                    } else {
                        ExtractedTerm term;
                        term.name = field.name;
                        term.cardinality = field.cardinality;
                        term.type = field.type;
                        term.baseCardinality = field.baseCardinality;
                        term.profileField = field.profileField;
                        term.scoped = true;
                        term.technical = field.technical;
                        for (const auto &node : nodes) {
                            ExtractedValue value{node.value(), node.lineNumber(), {}};
                            for (const auto &attribute : field.children) {
                                value.qualifiers.push_back(qualifier(attribute, document, &node));
                            }
                            term.values.push_back(std::move(value));
                        }
                        if (nodes.empty()) {
                            for (const auto &attribute : field.children) {
                                term.absentQualifiers.push_back(qualifier(attribute, document, nullptr));
                            }
                        }
                        scope.terms.emplace(field.id, std::move(term));
                    }
                }
            }

            std::vector<UnassignedMatch> unassigned;

        private:
            ExtractedGroup group(const Field &field, const Node *node) {
                ExtractedGroup result;
                result.name = field.name;
                result.cardinality = field.cardinality;
                result.line = node ? node->lineNumber() : 0;
                result.baseCardinality = field.baseCardinality;
                result.profileField = field.profileField;
                result.scoped = true;
                result.structural = field.structural;
                extract(field.children, node, result);
                return result;
            }

            void disambiguate(const std::vector<Field> &fields, const Node *parent,
                              std::vector<std::vector<Node>> &matches) {
                std::map<std::string_view, std::vector<std::size_t>> variants;
                for (std::size_t i = 0; i < fields.size(); ++i) {
                    if (fields[i].xpath != fields[i].rawXPath) {
                        variants[fields[i].rawXPath].push_back(i);
                    }
                }
                for (const auto &[raw, indices] : variants) {
                    std::unordered_map<const void *, std::size_t> counts;
                    for (auto i : indices) {
                        for (const auto &node : matches[i]) {
                            ++counts[node.identity()];
                        }
                    }
                    std::string ids;
                    for (auto i : indices) {
                        if (!ids.empty()) {
                            ids += " / ";
                        }
                        ids += fields[i].id;
                    }
                    for (const auto &node : document.selectNodes(raw, parent)) {
                        if (counts[node.identity()] != 1) {
                            unassigned.push_back({ids, node.name(), "No unique Factur-X 1.09.2 mapping variant", {node.value(), node.lineNumber(), {}}});
                        }
                    }
                    for (auto i : indices) {
                        auto &nodes = matches[i];
                        std::erase_if(nodes, [&counts](const Node &node) {
                            return counts.at(node.identity()) != 1;
                        });
                    }
                }
            }

            XmlDocument &document;
        };
    }

    std::string FacturXExtractor::detectProfile(XmlDocument &document) {
        const auto root = document.root();
        if (root.name() != "CrossIndustryInvoice" || root.namespaceUri() != ciiNamespace) {
            return {};
        }
        const auto &en = enModel();
        const auto identifier = document.evaluateString("normalize-space(" + en.identifierXPath + ")");
        if (identifier == en.identifier) {
            return std::string(enId);
        }
        if (identifier == extendedModel().identifier) {
            return std::string(extendedId);
        }
        return {};
    }

    ExtractionResult FacturXExtractor::extract(XmlDocument &document, std::string_view profile) {
        const auto detected = detectProfile(document);
        if (detected.empty()) {
            throw std::invalid_argument("Unsupported Factur-X BT-24 identifier (supported: EN16931 and EXTENDED)");
        }
        if (profile != automaticId && profile != detected) {
            throw std::invalid_argument("Selected Factur-X profile does not match BT-24");
        }
        const bool extended = detected == extendedId;
        const auto &model = extended ? extendedModel() : enModel();
        Extraction extraction(document);
        ExtractedGroup rootScope;
        const auto root = document.root();
        extraction.extract(model.fields, &root, rootScope);
        ExtractionResult result;
        result.syntax = "cii-d22b";
        result.terms = std::move(rootScope.terms);
        result.groups = std::move(rootScope.groups);
        result.unassigned = std::move(extraction.unassigned);
        result.hasProfileFields = extended;
        result.resolvedProfile = detected;
        return result;
    }

}
