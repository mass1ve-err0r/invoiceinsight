export const native = {
    async pickInvoice() {
        const response = await window.saucer.exposed.pickInvoice()

        if (response.error) {
            throw new Error(response.error)
        }

        return response.path || null
    },

    async inspectInvoice(config) {
        const response = await window.saucer.exposed.inspectInvoice({
            path: config.path,
            model: config.model,
            profile: config.profile
        })

        if (response.error) {
            throw new Error(response.error)
        }

        return response
    },

    async inspectInvoiceXml(xml, model, profile) {
        const response = await window.saucer.exposed.inspectInvoiceXml(xml, model, profile)

        if (response.error) {
            throw new Error(response.error)
        }

        return response
    }
}
