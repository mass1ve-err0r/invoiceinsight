//
// Created by Saadat Baig on 27.11.26.
//
#pragma once

#include <libxml/tree.h>
#include <libxml/xpath.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace InvoiceInsight {
    class XmlDocument final {
    public:
        class Node final {
        public:
            [[nodiscard]] std::string name() const;
            [[nodiscard]] std::string namespaceUri() const;
            [[nodiscard]] std::string value() const;
            [[nodiscard]] long lineNumber() const;
            [[nodiscard]] bool isWithin(const Node &ancestor) const noexcept;
            [[nodiscard]] std::optional<Node> parent() const;

            [[nodiscard]] const void *identity() const noexcept {
                return node;
            }

            [[nodiscard]] bool operator==(const Node &other) const noexcept = default;

        private:
            friend class XmlDocument;

            Node(std::shared_ptr<xmlDoc> document, xmlNodePtr node) noexcept;
            void ensureValid() const;

            std::shared_ptr<xmlDoc> document;
            xmlNodePtr node;
        };

        explicit XmlDocument(std::string_view xml);
        [[nodiscard]] static XmlDocument fromFile(const std::filesystem::path &path);

        XmlDocument(const XmlDocument &) = delete;
        XmlDocument &operator=(const XmlDocument &) = delete;
        XmlDocument(XmlDocument &&) = delete;
        XmlDocument &operator=(XmlDocument &&) = delete;

        [[nodiscard]] Node root() const;
        [[nodiscard]] std::vector<Node> selectNodes(std::string_view xpath, const Node *context = nullptr, std::optional<int> occurrence = std::nullopt);
        [[nodiscard]] std::string evaluateString(std::string_view xpath, const Node *context = nullptr, std::optional<int> occurrence = std::nullopt);

    private:
        using XPathResult = std::unique_ptr<xmlXPathObject, decltype(&xmlXPathFreeObject)>;
        using XPathContext = std::unique_ptr<xmlXPathContext, decltype(&xmlXPathFreeContext)>;

        [[nodiscard]] XPathResult evaluate(std::string_view xpath, const Node *context, std::optional<int> occurrence);

        // Destroy the XPath context before releasing the document.
        std::shared_ptr<xmlDoc> document;
        XPathContext xpathContext{nullptr, &xmlXPathFreeContext};
    };
}
