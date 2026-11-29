//
// Created by Saadat Baig on 29.11.26.
//
#include "attachment_extractor.h"

#include <qpdf/QPDF.hh>
#include <qpdf/QPDFEmbeddedFileDocumentHelper.hh>
#include <qpdf/QPDFFileSpecObjectHelper.hh>
#include <qpdf/Pipeline.hh>

#include <libxml/parser.h>
#include <libxml/tree.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <utility>


namespace InvoiceInsight
{
    namespace {
        constexpr std::size_t maxDecodedBytes = 64 * 1024 * 1024;

        class BoundedSink final: public Pipeline {
        public:
            explicit BoundedSink(std::size_t limit): Pipeline("InvoiceInsight attachment", nullptr), limit(limit) {}

            void write(const unsigned char *bytes, std::size_t length) override {
                if (length > limit - data.size()) {
                    throw std::runtime_error("PDF attachment extraction size limit exceeded");
                }
                if (length != 0) {
                    data.append(reinterpret_cast<const char *>(bytes), length);
                }
            }

            void finish() override {}

            std::string data;

        private:
            std::size_t limit;
        };

        bool isInvoiceFilename(std::string name) {
            std::ranges::transform(name, name.begin(), [](char c) {
                return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            });

            return name == "factur-x.xml"
                || name == "zugferd-invoice.xml"
                || name == "xrechnung.xml";
        }

        void openPdf(QPDF &pdf, const std::filesystem::path &path) {
            // Use QPDF's FILE* overload to preserve Unicode paths on Windows.
#ifdef _WIN32
            auto *file = _wfopen(path.c_str(), L"rb");
#else
            auto *file = std::fopen(path.c_str(), "rb");
#endif
            if (!file) {
                throw std::runtime_error("Unable to open PDF file");
            }
            // QPDF takes ownership of the FILE* when close_file is true.
            pdf.processFile("PDF file", file, true);
        }

        void openPdf(QPDF &pdf, std::string_view data) {
            if (data.empty()) {
                throw std::runtime_error("PDF data is empty");
            }
            pdf.processMemoryFile("PDF buffer", data.data(), data.size());
        }

        std::vector<PdfAttachment> extract(QPDF &pdf, bool invoiceOnly) {
            auto &helper = QPDFEmbeddedFileDocumentHelper::get(pdf);
            std::vector<PdfAttachment> result;
            std::size_t remaining = maxDecodedBytes;

            for (const auto &[key, fileSpec] : helper.getEmbeddedFiles()) {
                auto name = fileSpec->getFilename();
                if (name.empty()) {
                    name = key;
                }
                if (invoiceOnly && !isInvoiceFilename(name)) {
                    if (!isInvoiceFilename(key)) {
                        continue;
                    }
                    name = key;
                }

                auto stream = fileSpec->getEmbeddedFileStream();
                if (!stream.isStream()) {
                    throw std::runtime_error("Invalid embedded PDF attachment: " + name);
                }

                BoundedSink sink(remaining);
                // Decode generic PDF stream encodings, preserving binary file bytes.
                if (!stream.pipeStreamData(&sink, 0, qpdf_dl_generalized)) {
                    throw std::runtime_error("Unable to decode PDF attachment: " + name);
                }
                remaining -= sink.data.size();
                result.push_back({std::move(name), std::move(sink.data)});
            }

            return result;
        }

        bool isInvoiceXml(std::string_view data) {
            if (data.empty()) {
                return false;
            }

            // libxml2 >= 2.13, already supplied by InvoiceInsight.
            const std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)> document(
                xmlReadMemory(data.data(), static_cast<int>(data.size()), nullptr, nullptr,
                    XML_PARSE_NONET | XML_PARSE_NO_XXE | XML_PARSE_NOERROR | XML_PARSE_NOWARNING),
                xmlFreeDoc);

            if (!document || document->intSubset || document->extSubset) {
                return false;
            }
            const auto *root = xmlDocGetRootElement(document.get());
            if (!root || !root->ns || !root->ns->href) {
                return false;
            }

            return xmlStrEqual(root->name, BAD_CAST "CrossIndustryInvoice")
                && xmlStrEqual(root->ns->href,
                    BAD_CAST "urn:un:unece:uncefact:data:standard:CrossIndustryInvoice:100");
        }

        std::optional<PdfAttachment> invoice(QPDF &pdf) {
            auto candidates = extract(pdf, true);
            std::optional<PdfAttachment> result;

            for (auto &candidate : candidates) {
                if (!isInvoiceXml(candidate.data)) {
                    continue;
                }
                if (result) {
                    throw std::runtime_error("Multiple embedded invoice XML attachments found");
                }
                result = std::move(candidate);
            }
            if (!result && !candidates.empty()) {
                throw std::runtime_error("Named invoice attachment is not supported CII XML");
            }
            return result;
        }
    }

    std::vector<PdfAttachment> PdfAttachmentExtractor::extractAttachments(
        const std::filesystem::path &path) {
        QPDF pdf;
        openPdf(pdf, path);
        return extract(pdf, false);
    }

    std::vector<PdfAttachment> PdfAttachmentExtractor::extractAttachmentsFromMemory(
        std::string_view pdfData) {
        QPDF pdf;
        openPdf(pdf, pdfData);
        return extract(pdf, false);
    }

    std::optional<PdfAttachment> PdfAttachmentExtractor::extractInvoice(
        const std::filesystem::path &path) {
        QPDF pdf;
        openPdf(pdf, path);
        return invoice(pdf);
    }

    std::optional<PdfAttachment> PdfAttachmentExtractor::extractInvoiceFromMemory(
        std::string_view pdfData) {
        QPDF pdf;
        openPdf(pdf, pdfData);
        return invoice(pdf);
    }

}
