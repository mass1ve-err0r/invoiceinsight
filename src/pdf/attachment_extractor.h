//
// Created by Saadat Baig on 29.11.26.
//
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace InvoiceInsight
{
    struct PdfAttachment {
        std::string filename;
        std::string data;
    };

    class PdfAttachmentExtractor {
    public:
        [[nodiscard]] static std::vector<PdfAttachment> extractAttachments(const std::filesystem::path &path);

        [[nodiscard]] static std::vector<PdfAttachment> extractAttachmentsFromMemory(std::string_view pdfData);

        [[nodiscard]] static std::optional<PdfAttachment> extractInvoice(const std::filesystem::path &path);

        [[nodiscard]] static std::optional<PdfAttachment> extractInvoiceFromMemory(std::string_view pdfData);
    };

}
