//
// Created by Saadat Baig on 28.11.26.
//
#include "invoice_bindings.h"
#include "../../xml/extractor.h"
#include "../../xml/xml_document.h"

#include <libxml/uri.h>
#include <libxml/xmlmemory.h>
#include <simdjson.h>

#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>


namespace InvoiceInsight
{
    struct PickResult {
        std::string path;
        std::string error;
    };

    struct InspectionConfig {
        std::string path;
        std::string model;
        std::string profile;
    };

    struct InspectionResponse {
        std::string error;
        std::string xml;
        ExtractionResult result;
    };


    namespace {
        std::string selectedPath(const std::filesystem::path &path) {
            const auto utf8 = path.u8string();
            std::string value(utf8.begin(), utf8.end());

#ifdef __APPLE__
            // Saucer's Cocoa picker currently returns a file URL.
            if (value.starts_with("file://")) {
                value.erase(0, 7);

                if (value.starts_with("localhost/")) {
                    value.erase(0, 9);
                }

                if (!value.starts_with('/') || value.find("%00") != std::string::npos) {
                    throw std::runtime_error("Unsupported local file URL");
                }

                const auto release = [](char *ptr) { xmlFree(ptr); };
                const std::unique_ptr<char, decltype(release)> decoded(xmlURIUnescapeString(value.c_str(), 0, nullptr), release);

                if (!decoded) {
                    throw std::runtime_error("Unable to decode file path");
                }

                value = decoded.get();
            }
#endif
            return value;
        }

        std::string readXml(const std::string &path) {
            if (path.empty() || path.find('\0') != std::string::npos) {
                throw std::invalid_argument("Invalid invoice path");
            }

            const std::filesystem::path filename{std::u8string(path.begin(), path.end())};
            std::ifstream file(filename, std::ios::binary | std::ios::ate);

            if (!file) {
                throw std::runtime_error("Unable to open invoice");
            }

            const auto size = static_cast<std::streamoff>(file.tellg());

            if (size <= 0 || size > std::numeric_limits<int>::max()) {
                throw std::runtime_error("Invalid invoice file size");
            }

            std::string xml(static_cast<std::size_t>(size), '\0');
            file.seekg(0);

            if (!file.read(xml.data(), static_cast<std::streamsize>(xml.size()))) {
                throw std::runtime_error("Unable to read invoice");
            }

            return xml;
        }

        std::string detectSyntax(const XmlDocument &document, bool revised) {
            const auto root = document.root();
            const auto name = root.name();
            const auto uri = root.namespaceUri();

            if (name == "Invoice" && uri == "urn:oasis:names:specification:ubl:schema:xsd:Invoice-2") {
                return revised ? "ubl-2.5-invoice" : "ubl-2.1-invoice";
            }

            if (name == "CreditNote" && uri == "urn:oasis:names:specification:ubl:schema:xsd:CreditNote-2") {
                return revised ? "ubl-2.5-creditnote" : "ubl-2.1-creditnote";
            }

            if (name == "CrossIndustryInvoice" && uri == "urn:un:unece:uncefact:data:standard:CrossIndustryInvoice:100") {
                return revised ? "cii-d25a" : "cii-d16b";
            }

            throw std::runtime_error("Unsupported invoice XML root or namespace");
        }
        InspectionResponse inspectXml(std::string xml, const std::string &model, const std::string &profile,
                                      const SemanticModelRegistry &en16931_2017, const SemanticModelRegistry &en16931_2026) {
            if (model != "en16931-2017" && model != "en16931-2026") {
                throw std::invalid_argument("Unsupported semantic model");
            }

            if (xml.empty() || xml.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                throw std::runtime_error("Invalid invoice file size");
            }

            if (xml.find('\0') != std::string::npos || !simdjson::validate_utf8(xml.data(), xml.size())) {
                throw std::runtime_error("The XML preview currently requires UTF-8 encoded files");
            }

            const bool revised = model == "en16931-2026";
            const auto &registry = revised ? en16931_2026 : en16931_2017;
            XmlDocument document(xml);
            const auto syntax = detectSyntax(document, revised);
            const SemanticModelRegistry *extension = nullptr;

            std::string_view overrideResource;
            if (profile != "none") {
                if (revised) {
                    throw std::invalid_argument("Selected profile requires EN 16931:2017");
                }
                if (profile == "peppol-bis-billing-3.0") {
                    overrideResource = "profiles/peppol-bis-billing-3.0.json";
                } else if (profile == "xrechnung-3.0" || profile == "xrechnung-3.0-extension") {
                    overrideResource = "profiles/xrechnung-3.0.json";
                    if (profile == "xrechnung-3.0-extension") {
                        if (syntax != "ubl-2.1-invoice") {
                            throw std::invalid_argument("XRechnung Extension requires UBL Invoice");
                        }
                        static const SemanticModelRegistry xrechnung("profiles/xrechnung-3.0-extension.json");
                        extension = &xrechnung;
                    }
                } else {
                    throw std::invalid_argument("Unknown semantic profile");
                }
            }

            auto result = InvoiceExtractor(registry, overrideResource, extension).extract(document, syntax);

            return {.error = {}, .xml = std::move(xml), .result = std::move(result)};
        }
    }

    void bindInvoiceInspection(saucer::smartview &webview, saucer::modules::desktop &desktop,
                               const SemanticModelRegistry &en16931_2017, const SemanticModelRegistry &en16931_2026) {
        webview.expose("pickInvoice", [&desktop]() -> PickResult {
            try {
                auto result = desktop.pick<saucer::modules::picker::type::file>({.filters = {"*.xml", "*.XML"}});

                if (!result.has_value() || result.value().empty()) {
                    return {};
                }

                return {.path = selectedPath(result.value()), .error = {}};
            } catch (const std::exception &error) {
                return {.path = {}, .error = error.what()};
            }
        });

        webview.expose("inspectInvoice", [&en16931_2017, &en16931_2026](const InspectionConfig &config) -> InspectionResponse {
            try {
                return inspectXml(readXml(config.path), config.model, config.profile, en16931_2017, en16931_2026);
            } catch (const std::exception &error) {
                return {.error = error.what(), .xml = {}, .result = {}};
            }
        });

        webview.expose("inspectInvoiceXml", [&en16931_2017, &en16931_2026](const std::string &xml, const std::string &model, const std::string &profile) -> InspectionResponse {
            try {
                return inspectXml(xml, model, profile, en16931_2017, en16931_2026);
            } catch (const std::exception &error) {
                return {.error = error.what(), .xml = {}, .result = {}};
            }
        });
    }

}
