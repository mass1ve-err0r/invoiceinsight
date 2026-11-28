<script setup>
import { computed, markRaw, ref } from 'vue'
import { native } from '@/api/native'
import DocumentTabs from '@/components/DocumentTabs.vue'
import LandingView from '@/views/LandingView.vue'
import InvoiceExplorerView from '@/views/InvoiceExplorerView.vue'

let nextId = 1

function createDocument() {
    return {
        id: nextId++,
        config: { path: '', filename: '', model: 'en16931-2017' },
        xml: '',
        result: null,
        selectedLine: null,
        highlightRequest: 0,
        showMissing: false,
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
        : await native.inspectInvoiceXml(xml, config.model)
    document.config = config
    document.xml = response.xml
    document.result = markRaw(response.result)
    document.selectedLine = null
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
            await inspect(document, { ...document.config, path, filename: '' })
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

    if (files.length !== 1 || !/\.xml$/i.test(files[0].name)) {
        document.error = 'Please drop a single XML file.'
        return
    }

    document.busy = true

    try {
        const file = files[0]
        const xml = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true })
            .decode(await file.arrayBuffer())

        await inspect(document, { ...document.config, path: '', filename: file.name }, xml)
    } catch (error) {
        document.error = error.message || String(error)
    } finally {
        document.busy = false
    }
}

async function changeModel(document, model) {
    if (document.busy || document.config.model === model) {
        return
    }

    if (!document.result) {
        document.config.model = model
        return
    }

    await reload(document, { ...document.config, model })
}

async function reload(document, config = { ...document.config }) {
    if (document.busy || !document.result) {
        return
    }

    if (!config.path && config.model === document.config.model) {
        await openFile(document)
        return
    }

    document.busy = true
    document.error = ''

    try {
        await inspect(document, config, config.path ? null : document.xml)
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
            :key="activeDocument.id"
            :model="activeDocument.config.model"
            :busy="activeDocument.busy"
            :error="activeDocument.error"
            @open="openFile(activeDocument)"
            @drop-file="openDroppedFile(activeDocument, $event)"
            @model="changeModel(activeDocument, $event)"
        />

        <InvoiceExplorerView
            v-else
            :key="activeDocument.id"
            :document="activeDocument"
            @reload="reload(activeDocument)"
            @model="changeModel(activeDocument, $event)"
            @highlight="highlight(activeDocument, $event)"
            @missing="activeDocument.showMissing = $event"
            @split="activeDocument.split = $event"
        />
    </main>
</template>
