//
// Created by Saadat Baig on 27.11.26.
//
#include "xml_document.h"

#include <libxml/parser.h>
#include <libxml/xpathInternals.h>
#include <libxml/xmlerror.h>
#include <libxml/xmlmemory.h>

#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>


namespace {
    struct XmlStringDeleter {
        void operator()(xmlChar *value) const noexcept {
            xmlFree(value);
        }
    };

    using XmlString = std::unique_ptr<xmlChar, XmlStringDeleter>;
    using ParserContext = std::unique_ptr<xmlParserCtxt, decltype(&xmlFreeParserCtxt)>;

    std::string copyString(const xmlChar *value) {
        return value ? std::string(reinterpret_cast<const char *>(value)) : std::string{};
    }

    std::string errorMessage(std::string message, const xmlError *error) {
        if (error && error->message) {
            message += ": ";
            message += error->message;
        }

        return message;
    }

    // XPath 1.0 uses double for its numeric type. An int occurrence is exact.
    xmlXPathObjectPtr lookupVariable(void *data, const xmlChar *name, const xmlChar *namespaceUri) noexcept {
        if (!data || namespaceUri || !xmlStrEqual(name, BAD_CAST "occurrence")) {
            return nullptr;
        }

        return xmlXPathNewFloat(static_cast<double>(*static_cast<const int *>(data)));
    }
}


namespace InvoiceInsight {
    XmlDocument::Node::Node(std::shared_ptr<xmlDoc> document, xmlNodePtr node) noexcept
        : document(std::move(document)), node(node) {
    }

    void XmlDocument::Node::ensureValid() const {
        if (!document || !node) {
            throw std::logic_error("Invalid XML node");
        }
    }

    std::string XmlDocument::Node::name() const {
        ensureValid();
        return copyString(node->name);
    }

    std::string XmlDocument::Node::namespaceUri() const {
        ensureValid();

        xmlNsPtr ns = nullptr;

        if (node->type == XML_ELEMENT_NODE) {
            ns = node->ns;
        } else if (node->type == XML_ATTRIBUTE_NODE) {
            ns = reinterpret_cast<xmlAttrPtr>(node)->ns;
        }

        return ns ? copyString(ns->href) : std::string{};
    }

    std::string XmlDocument::Node::value() const {
        ensureValid();

        XmlString content{xmlNodeGetContent(node)};

        if (!content) {
            throw std::runtime_error("Unable to read XML node content");
        }

        return copyString(content.get());
    }

    long XmlDocument::Node::lineNumber() const {
        ensureValid();

        if (node->type == XML_ATTRIBUTE_NODE) {
            return xmlGetLineNo(node->parent);
        }

        return xmlGetLineNo(node);
    }

    bool XmlDocument::Node::isWithin(const Node &ancestor) const noexcept {
        if (!document || document != ancestor.document) {
            return false;
        }

        // Inclusive: a group and a term can share the same source node.
        for (auto current = node; current; current = current->parent) {
            if (current == ancestor.node) {
                return true;
            }
        }

        return false;
    }

    std::optional<XmlDocument::Node> XmlDocument::Node::parent() const {
        ensureValid();

        if (!node->parent || node->parent->type != XML_ELEMENT_NODE) {
            return std::nullopt;
        }

        return Node(document, node->parent);
    }

    XmlDocument::XmlDocument(std::string_view xml) {
        if (xml.empty() || xml.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            throw std::invalid_argument("Invalid XML input size");
        }

        ParserContext parser{xmlNewParserCtxt(), &xmlFreeParserCtxt};

        if (!parser) {
            throw std::bad_alloc{};
        }

        constexpr int options = XML_PARSE_NO_XXE |
                        XML_PARSE_NONET |
                        XML_PARSE_NO_SYS_CATALOG |
                        XML_PARSE_COMPACT |
                        XML_PARSE_NOERROR |
                        XML_PARSE_NOWARNING |
                        XML_PARSE_BIG_LINES;

        auto parsed = xmlCtxtReadMemory(parser.get(), xml.data(), static_cast<int>(xml.size()), nullptr, nullptr, options);

        if (!parsed) {
            throw std::runtime_error(errorMessage("Unable to parse XML", xmlCtxtGetLastError(parser.get())));
        }

        document = std::shared_ptr<xmlDoc>(parsed, &xmlFreeDoc);

        if (document->intSubset || document->extSubset) {
            throw std::runtime_error("XML documents containing a DTD are not supported");
        }

        if (!xmlDocGetRootElement(document.get())) {
            throw std::runtime_error("XML document has no root element");
        }

        xpathContext.reset(xmlXPathNewContext(document.get()));

        if (!xpathContext) {
            throw std::bad_alloc{};
        }

        // Report XPath errors as exceptions instead of writing to stderr.
        xmlXPathSetErrorHandler(xpathContext.get(), [](void *, const xmlError *) {}, nullptr);

        // Reuse temporary XPath objects within this document's context.
        if (xmlXPathContextSetCache(xpathContext.get(), 1, -1, 0) != 0) {
            throw std::runtime_error("Unable to initialize XPath object cache");
        }
    }

    XmlDocument XmlDocument::fromFile(const std::filesystem::path &path) {
        // Read a native filesystem path, not a URL interpreted by libxml2.
        std::ifstream file(path, std::ios::binary | std::ios::ate);

        if (!file) {
            throw std::runtime_error("Unable to open XML file");
        }

        const auto size = static_cast<std::streamoff>(file.tellg());

        if (size <= 0 || size > std::numeric_limits<int>::max()) {
            throw std::runtime_error("Invalid XML file size");
        }

        std::string xml(static_cast<std::size_t>(size), '\0');
        file.seekg(0);

        if (!file.read(xml.data(), static_cast<std::streamsize>(xml.size()))) {
            throw std::runtime_error("Unable to read XML file");
        }

        return XmlDocument(xml);
    }

    XmlDocument::Node XmlDocument::root() const {
        return Node(document, xmlDocGetRootElement(document.get()));
    }

    XmlDocument::XPathResult XmlDocument::evaluate(std::string_view xpath, const Node *context, std::optional<int> occurrence) {
        if (xpath.empty() || xpath.find('\0') != std::string_view::npos) {
            throw std::invalid_argument("Invalid XPath expression");
        }

        if (occurrence && *occurrence <= 0) {
            throw std::invalid_argument("XPath occurrence must be one-based");
        }

        if (context && context->document != document) {
            throw std::invalid_argument("XPath context node belongs to another document or is invalid");
        }

        const std::string expression(xpath);
        auto contextNode = context ? context->node : xmlDocGetRootElement(document.get());

        if (xmlXPathSetContextNode(contextNode, xpathContext.get()) != 0) {
            throw std::runtime_error("Unable to set XPath context node");
        }

        xmlResetError(&xpathContext->lastError);

        if (occurrence) {
            xmlXPathRegisterVariableLookup(xpathContext.get(), &lookupVariable, &*occurrence);
        }

        XPathResult result{
            xmlXPathEvalExpression(reinterpret_cast<const xmlChar *>(expression.c_str()), xpathContext.get()),
            &xmlXPathFreeObject
        };

        // Never retain a pointer to the call-local occurrence value.
        xmlXPathRegisterVariableLookup(xpathContext.get(), nullptr, nullptr);

        if (!result) {
            throw std::runtime_error(errorMessage("XPath evaluation failed: " + expression, &xpathContext->lastError));
        }

        return result;
    }

    std::vector<XmlDocument::Node> XmlDocument::selectNodes(std::string_view xpath, const Node *context, std::optional<int> occurrence) {
        auto result = evaluate(xpath, context, occurrence);

        if (result->type != XPATH_NODESET) {
            throw std::runtime_error("XPath expression must return a node set");
        }

        auto *nodes = result->nodesetval;
        std::vector<Node> matches;

        if (!nodes || nodes->nodeNr == 0) {
            return matches;
        }

        // XPath namespace-axis results are owned by the XPath result, not the DOM.
        // They cannot safely be returned as ordinary document node handles.
        for (int i = 0; i < nodes->nodeNr; ++i) {
            if (nodes->nodeTab[i]->type == XML_NAMESPACE_DECL) {
                throw std::runtime_error("XPath namespace-axis nodes are not supported");
            }
        }

        if (nodes->nodeNr > 1) {
            xmlXPathNodeSetSort(nodes);
        }

        matches.reserve(static_cast<std::size_t>(nodes->nodeNr));

        for (int i = 0; i < nodes->nodeNr; ++i) {
            matches.push_back(Node(document, nodes->nodeTab[i]));
        }

        return matches;
    }

    std::string XmlDocument::evaluateString(std::string_view xpath, const Node *context, std::optional<int> occurrence) {
        auto result = evaluate(xpath, context, occurrence);

        if (result->type == XPATH_STRING && result->stringval) {
            return copyString(result->stringval);
        }

        XmlString value{xmlXPathCastToString(result.get())};

        if (!value) {
            throw std::runtime_error("Unable to convert XPath result to a string");
        }

        return copyString(value.get());
    }

}
