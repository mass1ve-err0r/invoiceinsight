//
// Created by Saadat Baig on 25.11.26.
//
#include "service_registry.h"
#include "bindings/invoice_bindings.h"


namespace InvoiceInsight
{
    ServiceRegistry::ServiceRegistry(saucer::application *app): desktop(app) { }

    void ServiceRegistry::bind(saucer::smartview &webview)
    {
        bindInvoiceInspection(webview, desktop, en16931_2017, en16931_2026);
    }

}
