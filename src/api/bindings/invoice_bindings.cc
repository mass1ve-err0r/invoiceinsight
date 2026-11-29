//
// Created by Saadat Baig on 28.11.26.
//
#include "invoice_bindings.h"
#include "../../parsers/xml.h"
#include "../../parsers/facturx.h"
#include "../../xml/xml_document.h"
#include "../../pdf/attachment_extractor.h"

#include <qpdf/QUtil.hh>

#include <libxml/uri.h>
#include <libxml/xmlmemory.h>
#include <simdjson.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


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


    struct PdfPayload {
        std::string filename;
        std::size_t size = 0;
        bool selectable = false;
        std::string xml;
        std::string profile = "none";
        std::string declaredProfile;
        std::string warning;
        bool partial = false;
        std::string reason;
    };

    struct PdfResponse {
        std::string error;
        std::vector<PdfPayload> attachments;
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
            if (profile == "zugferd-2.5.2" || profile == "zugferd-2.5.2-en16931" || profile == "zugferd-2.5.2-extended") {
                if (revised || syntax != "cii-d16b") {
                    throw std::invalid_argument("ZUGFeRD 2.5.2 requires CII with EN 16931:2017 as the base reference");
                }
                auto result = FacturXExtractor::extract(document, profile);
                return {.error = {}, .xml = std::move(xml), .result = std::move(result)};
            }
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

        std::string lowerAscii(std::string value) {
            std::ranges::transform(value, value.begin(), [](char c) {
                return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            });
            return value;
        }

        std::filesystem::path utf8Path(const std::string &value) {
            if (value.empty() || value.find('\0') != std::string::npos) {
                throw std::invalid_argument("Invalid file path");
            }
            return std::filesystem::path{std::u8string(value.begin(), value.end())};
        }

        void detectPdfProfile(PdfPayload &payload, XmlDocument &document, const std::string &syntax) {
            const bool cii = syntax == "cii-d16b";
            const auto identifier = document.evaluateString(cii
                ? "normalize-space(/*[local-name()='CrossIndustryInvoice']/*[local-name()='ExchangedDocumentContext']/*[local-name()='GuidelineSpecifiedDocumentContextParameter']/*[local-name()='ID'])"
                : "normalize-space(/*/*[local-name()='CustomizationID'])");
            const auto name = lowerAscii(payload.filename);
            constexpr std::string_view xr = "urn:cen.eu:en16931:2017#compliant#urn:xeinkauf.de:kosit:xrechnung_3.0";
            constexpr std::string_view xrExtension = "urn:cen.eu:en16931:2017#compliant#urn:xeinkauf.de:kosit:xrechnung_3.0#conformant#urn:xeinkauf.de:kosit:extension:xrechnung_3.0";
            constexpr std::string_view peppol = "urn:cen.eu:en16931:2017#compliant#urn:fdc:peppol.eu:2017:poacc:billing:3.0";
            constexpr std::string_view en16931 = "urn:cen.eu:en16931:2017";
            const bool hybridName = name == "factur-x.xml" || name == "zugferd-invoice.xml";

            if (identifier == xr) {
                payload.profile = "xrechnung-3.0";
            } else if (identifier == xrExtension && syntax == "ubl-2.1-invoice") {
                payload.profile = "xrechnung-3.0-extension";
            } else if (identifier == peppol && !cii) {
                payload.profile = "peppol-bis-billing-3.0";
            } else if (identifier == en16931) {
                if (cii) {
                    payload.profile = "zugferd-2.5.2-en16931";
                }
                if (name == "xrechnung.xml") {
                    payload.warning = "The attachment is named xrechnung.xml, but BT-24 declares EN 16931, not XRechnung. Using the declared model.";
                }
            } else if (cii && identifier == "urn:cen.eu:en16931:2017#conformant#urn:factur-x.eu:1p0:extended") {
                payload.profile = "zugferd-2.5.2-extended";
            } else if (identifier.empty() && name == "xrechnung.xml") {
                payload.profile = "xrechnung-3.0";
                payload.warning = "XRechnung 3.0 inferred from attachment name; BT-24 is absent.";
            } else {
                // The same Factur-X filename is used for every profile. Never
                // invent cardinality restrictions for a profile we do not model.
                if (identifier == "urn:factur-x.eu:1p0:minimum") {
                    payload.declaredProfile = "Factur-X MINIMUM";
                } else if (identifier == "urn:factur-x.eu:1p0:basicwl") {
                    payload.declaredProfile = "Factur-X BASIC WL";
                } else if (identifier == "urn:cen.eu:en16931:2017#compliant#urn:factur-x.eu:1p0:basic") {
                    payload.declaredProfile = "Factur-X BASIC";
                } else if (identifier == "urn:cen.eu:en16931:2017#conformant#urn:factur-x.eu:1p0:extended") {
                    payload.declaredProfile = "Factur-X EXTENDED";
                } else if (identifier == xrExtension) {
                    payload.declaredProfile = "XRechnung Extension";
                } else {
                    payload.declaredProfile = hybridName ? "ZUGFeRD / Factur-X (unresolved profile)" : "Unresolved profile";
                }
                payload.partial = true;
                payload.warning = "Profile not supported: " + (identifier.empty() ? std::string("BT-24 absent") : identifier)
                    + ". Showing EN 16931:2017 base mappings only; missing-item filters are disabled.";
            }
        }

        PdfResponse preparePdf(std::vector<PdfAttachment> attachments) {
            PdfResponse response;
            for (auto &attachment : attachments) {
                PdfPayload payload;
                payload.filename = std::move(attachment.filename);
                payload.size = attachment.data.size();
                // Only send UTF-8 invoice XML across the JSON bridge, never arbitrary binary attachments.
                if (!simdjson::validate_utf8(payload.filename.data(), payload.filename.size())) {
                    payload.filename = "Unnamed attachment";
                }
                if (attachment.data.empty() || attachment.data.find('\0') != std::string::npos
                    || !simdjson::validate_utf8(attachment.data.data(), attachment.data.size())) {
                    payload.reason = "Not a supported UTF-8 invoice XML";
                    } else {
                        try {
                            XmlDocument document(attachment.data);
                            const auto syntax = detectSyntax(document, false);
                            detectPdfProfile(payload, document, syntax);
                            payload.xml = std::move(attachment.data);
                            payload.selectable = true;
                        } catch (const std::exception &) {
                            payload.reason = "Not a supported invoice XML";
                        }
                    }
                response.attachments.push_back(std::move(payload));
            }
            return response;
        }

        std::string decodePdf(const std::string &hex) {
            constexpr std::size_t maxHexSize = 2 * 32 * 1024 * 1024;
            if (hex.empty() || hex.size() > maxHexSize || hex.size() % 2 != 0
                || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
                throw std::invalid_argument("Invalid PDF data or PDF exceeds 32 MiB drop limit");
                }
            return QUtil::hex_decode(hex);
        }

        // The desktop module exposes a folder picker. Save the original XML bytes
        // with the attachment basename, without overwriting an existing file.
        PickResult saveXml(saucer::modules::desktop &desktop, const std::string &filename, const std::string &xml) {
            if (xml.empty() || xml.size() > 64 * 1024 * 1024) {
                throw std::invalid_argument("Invalid attachment size");
            }
            const auto separator = filename.find_last_of("/\\");
            std::string name = separator == std::string::npos ? filename : filename.substr(separator + 1);
            for (auto &c : name) {
                if (static_cast<unsigned char>(c) < 32 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) {
                    c = '_';
                }
            }
            if (name.empty() || name == "." || name == "..") {
                name = "invoice.xml";
            }
            if (!lowerAscii(name).ends_with(".xml")) {
                name += ".xml";
            }
            auto directory = desktop.pick<saucer::modules::picker::type::folder>({});
            if (!directory.has_value() || directory.value().empty()) {
                return {};
            }
            const auto path = utf8Path(selectedPath(directory.value())) / utf8Path(name);
#ifdef _WIN32
            auto *raw = _wfopen(path.c_str(), L"wbx");
#else
            auto *raw = std::fopen(path.c_str(), "wbx");
#endif
            if (!raw) {
                throw std::runtime_error("Unable to create XML file (it may already exist)");
            }
            const auto written = std::fwrite(xml.data(), 1, xml.size(), raw);
            const auto closed = std::fclose(raw);
            if (written != xml.size() || closed != 0) {
                throw std::runtime_error("Unable to write the complete XML file");
            }
            const auto utf8 = path.u8string();
            return {.path = std::string(utf8.begin(), utf8.end()), .error = {}};
        }
    }

    void bindInvoiceInspection(saucer::smartview &webview, saucer::modules::desktop &desktop,
                               const SemanticModelRegistry &en16931_2017, const SemanticModelRegistry &en16931_2026) {
        webview.expose("pickInvoice", [&desktop]() -> PickResult {
            try {
                auto result = desktop.pick<saucer::modules::picker::type::file>({.filters = {"*.xml", "*.XML", "*.pdf", "*.PDF"}});

                if (!result.has_value() || result.value().empty()) {
                    return {};
                }

                return {.path = selectedPath(result.value()), .error = {}};
            } catch (const std::exception &error) {
                return {.path = {}, .error = error.what()};
            }
        });

        webview.expose("readPdfAttachments", [](const std::string &path) -> PdfResponse {
            try {
                return preparePdf(PdfAttachmentExtractor::extractAttachments(utf8Path(path)));
            } catch (const std::exception &error) {
                return {.error = error.what(), .attachments = {}};
            }
        });

        webview.expose("readPdfAttachmentsFromMemory", [](const std::string &hex) -> PdfResponse {
            try {
                const auto data = decodePdf(hex);
                return preparePdf(PdfAttachmentExtractor::extractAttachmentsFromMemory(data));
            } catch (const std::exception &error) {
                return {.error = error.what(), .attachments = {}};
            }
        });

        webview.expose("saveEmbeddedXml", [&desktop](const std::string &filename, const std::string &xml) -> PickResult {
            try {
                return saveXml(desktop, filename, xml);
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
