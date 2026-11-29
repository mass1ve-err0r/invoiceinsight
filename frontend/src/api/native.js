async function checked(promise) {
    const response = await promise
    if (response.error) {
        throw new Error(response.error)
    }
    return response
}

const hexBytes = Array.from({ length: 256 }, (_, value) => value.toString(16).padStart(2, '0'))

export const native = {
    async readPdfAttachments(path) {
        return (await checked(window.saucer.exposed.readPdfAttachments(path))).attachments
    },

    async readPdfAttachmentsFromFile(file) {
        if (file.size > 32 * 1024 * 1024) {
            throw new Error('Dropped PDFs are limited to 32 MiB. Use the native file picker for larger PDFs.')
        }
        const bytes = new Uint8Array(await file.arrayBuffer())
        const chunks = []
        for (let offset = 0; offset < bytes.length; offset += 16384) {
            chunks.push(Array.from(bytes.subarray(offset, offset + 16384), value => hexBytes[value]).join(''))
        }
        return (await checked(window.saucer.exposed.readPdfAttachmentsFromMemory(chunks.join('')))).attachments
    },

    async saveEmbeddedXml(filename, xml) {
        return (await checked(window.saucer.exposed.saveEmbeddedXml(filename, xml))).path || null
    },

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
