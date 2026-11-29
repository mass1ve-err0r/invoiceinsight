<script setup>
import { computed, markRaw, ref } from 'vue'
import { native } from '@/api/native'
import DocumentTabs from '@/components/DocumentTabs.vue'
import LandingView from '@/views/LandingView.vue'
import InvoiceExplorerView from '@/views/InvoiceExplorerView.vue'
import PdfAttachmentDialog from '@/components/PdfAttachmentDialog.vue'

let nextId = 1

function createDocument() {
    return {
        id: nextId++,
        config: { path: '', filename: '', model: 'en16931-2017', profile: 'none', attachment: null },
        pendingPdf: null,
        savedPath: '',
        xml: '',
        result: null,
        selectedLine: null,
        highlightRequest: 0,
        showMissing: false,
        showMissingOptional: false,
        mergeLists: false,
        search: '',
        showProfile: false,
        split: 52,
        busy: false,
        error: ''
    }
}

const documents = ref([createDocument()])
const activeId = ref(documents.value[0].id)
const activeDocument = computed(() => documents.value.find(document => document.id === activeId.value))

function addTab() {
    const document = createDocument()
    documents.value.push(document)
    activeId.value = document.id
}

function closeTab(id) {
    const index = documents.value.findIndex(document => document.id === id)

    if (index === -1) {
        return
    }

    documents.value.splice(index, 1)

    if (!documents.value.length) {
        addTab()
    } else if (activeId.value === id) {
        activeId.value = documents.value[Math.min(index, documents.value.length - 1)].id
    }
}

async function inspect(document, config, xml = null) {
    const response = xml === null
        ? await native.inspectInvoice(config)
        : await native.inspectInvoiceXml(xml, config.model, config.profile)
    if (document.config.profile !== config.profile) {
        document.showProfile = false
    }

    document.config = config
    document.savedPath = ''
    if (config.attachment?.partial) {
        document.showMissing = false
        document.showMissingOptional = false
    }
    document.xml = response.xml
    document.result = markRaw(response.result)
    document.selectedLine = null
}

async function inspectPdfAttachment(document, config, attachment) {
    await inspect(document, {
        ...config,
        model: 'en16931-2017',
        profile: attachment.profile,
        attachment: {
            filename: attachment.filename,
            declaredProfile: attachment.declaredProfile,
            warning: attachment.warning,
            partial: attachment.partial
        }
    }, attachment.xml)
}

async function openPdf(document, config, attachments, previousAttachment = null) {
    const supported = attachments.filter(attachment => attachment.selectable)
    if (!supported.length) {
        throw new Error('No supported invoice XML attachment found in this PDF.')
    }

    // On reload, keep the same attachment if it is still uniquely identifiable.
    const previous = previousAttachment
        ? supported.filter(attachment => attachment.filename === previousAttachment.filename)
        : []
    if (previous.length === 1) {
        await inspectPdfAttachment(document, config, previous[0])
    } else if (attachments.length === 1) {
        await inspectPdfAttachment(document, config, supported[0])
    } else {
        document.pendingPdf = markRaw({ config, attachments })
    }
}

async function selectAttachment(document, index) {
    const pending = document.pendingPdf
    const attachment = pending?.attachments[index]
    if (!attachment?.selectable || document.busy) {
        return
    }
    document.pendingPdf = null
    document.busy = true
    document.error = ''
    try {
        await inspectPdfAttachment(document, pending.config, attachment)
    } catch (error) {
        document.error = error.message || String(error)
    } finally {
        document.busy = false
    }
}

async function saveAttachment(document) {
    if (!document.config.attachment || document.busy) {
        return
    }
    document.busy = true
    document.error = ''
    document.savedPath = ''
    try {
        document.savedPath = await native.saveEmbeddedXml(document.config.attachment.filename, document.xml) || ''
    } catch (error) {
        document.error = error.message || String(error)
    } finally {
        document.busy = false
    }
}

async function openFile(document) {
    if (document.busy) {
        return
    }

    document.busy = true
    document.error = ''

    try {
        const path = await native.pickInvoice()

        if (path) {
            const config = { ...document.config, path, filename: '', attachment: null }
            if (/\.pdf$/i.test(path)) {
                await openPdf(document, config, await native.readPdfAttachments(path), document.config.attachment)
            } else {
                // A dropped PDF's reload picker may also be used to select a new XML.
                if (document.config.attachment) {
                    config.profile = 'none'
                }
                await inspect(document, config)
            }
        }
    } catch (error) {
        document.error = error.message || String(error)
    } finally {
        document.busy = false
    }
}

async function openDroppedFile(document, files) {
    if (document.busy) {
        return
    }

    document.error = ''

    if (files.length !== 1 || !/\.(xml|pdf)$/i.test(files[0].name)) {
        document.error = 'Please drop a single XML or PDF file.'
        return
    }

    document.busy = true

    try {
        const file = files[0]
        const config = { ...document.config, path: '', filename: file.name, attachment: null }
        if (/\.pdf$/i.test(file.name)) {
            await openPdf(document, config, await native.readPdfAttachmentsFromFile(file))
        } else {
            const xml = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true })
                .decode(await file.arrayBuffer())
            await inspect(document, config, xml)
        }
    } catch (error) {
        document.error = error.message || String(error)
    } finally {
        document.busy = false
    }
}

async function changeModel(document, model) {
    if (document.busy || document.config.profile !== 'none' || document.config.model === model) {
        return
    }

    const profile = 'none'

    if (!document.result) {
        document.config = { ...document.config, model, profile }
        return
    }

    await reload(document, { ...document.config, model, profile })
}

function changeProfile(document, profile) {
    if (document.busy || document.result) {
        return
    }

    document.config = {
        ...document.config,
        model: profile === 'none' ? document.config.model : 'en16931-2017',
        profile
    }
}

async function reload(document, config = { ...document.config }) {
    if (document.busy || !document.result) {
        return
    }

    if (!config.path && config.model === document.config.model && config.profile === document.config.profile) {
        await openFile(document)
        return
    }

    document.busy = true
    document.error = ''

    try {
        if (config.attachment) {
            await openPdf(document, config, await native.readPdfAttachments(config.path), config.attachment)
        } else {
            await inspect(document, config, config.path ? null : document.xml)
        }
    } catch (error) {
        document.error = error.message || String(error)
    } finally {
        document.busy = false
    }
}

function highlight(document, line) {
    document.selectedLine = line
    document.highlightRequest++
}
</script>

<template>
    <main class="flex h-screen min-h-0 flex-col overflow-hidden bg-background text-foreground">
        <DocumentTabs
            :documents="documents"
            :active-id="activeId"
            @activate="activeId = $event"
            @add="addTab"
            @close="closeTab"
        />

        <LandingView
            v-if="!activeDocument.result"
            :key="`landing-${activeDocument.id}`"
            :model="activeDocument.config.model"
            :profile="activeDocument.config.profile"
            :busy="activeDocument.busy"
            :error="activeDocument.error"
            @open="openFile(activeDocument)"
            @drop-file="openDroppedFile(activeDocument, $event)"
            @model="changeModel(activeDocument, $event)"
            @profile="changeProfile(activeDocument, $event)"
        />

        <InvoiceExplorerView
            v-else
            :key="`explorer-${activeDocument.id}`"
            :document="activeDocument"
            @reload="reload(activeDocument)"
            @save-attachment="saveAttachment(activeDocument)"
            @highlight="highlight(activeDocument, $event)"
            @missing="activeDocument.showMissing = $event"
            @missing-optional="activeDocument.showMissingOptional = $event"
            @merge-lists="activeDocument.mergeLists = $event"
            @search="activeDocument.search = $event"
            @profile-visibility="activeDocument.showProfile = $event"
            @split="activeDocument.split = $event"
        />

        <PdfAttachmentDialog
            v-if="activeDocument.pendingPdf"
            :key="`pdf-${activeDocument.id}`"
            :attachments="activeDocument.pendingPdf.attachments"
            @select="selectAttachment(activeDocument, $event)"
            @cancel="activeDocument.pendingPdf = null"
        />
    </main>
</template>
