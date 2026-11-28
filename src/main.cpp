//
// Created by Saadat Baig on 25.11.26.
//
#include <saucer/smartview.hpp>
#include <saucer/embedded/all.hpp>

#include "api/service_registry.h"


coco::stray start(saucer::application *app) {
    auto window = saucer::window::create(app).value();
    auto webview = saucer::smartview::create({.window = window});

    InvoiceInsight::ServiceRegistry serviceRegistry(app);
    serviceRegistry.bind(*webview);

    window->set_title("InvoiceInsight");
    window->set_size({.w = 1200, .h = 800});
    window->set_min_size({.w = 1100, .h = 700});

    webview->embed(saucer::embedded::all());
    webview->serve("/index.html");

    window->show();

    co_await app->finish();
}


int main() {
    saucer::result<saucer::application> app = saucer::application::create({
        .id = "invoiceinsight"
    });

    return app->run(start);
}
