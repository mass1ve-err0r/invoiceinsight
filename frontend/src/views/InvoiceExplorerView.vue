<script setup>
import { computed, ref } from 'vue'
import { Download } from 'lucide-vue-next'
import { Button } from '@/shadcn/components/ui/button'
import { Input } from '@/shadcn/components/ui/input'
import {
    Dialog, DialogContent, DialogDescription, DialogFooter, DialogHeader, DialogTitle
} from '@/shadcn/components/ui/dialog'
import InvoiceBrowser from '@/components/InvoiceBrowser.vue'
import XmlPreview from '@/components/XmlPreview.vue'

const props = defineProps({ document: { type: Object, required: true } })
const emit = defineEmits(['reload', 'highlight', 'missing', 'missing-optional', 'merge-lists', 'search', 'split', 'profile-visibility', 'save-attachment'])
const profileSelected = computed(() => props.document.config.profile !== 'none')
const profileSupported = computed(() => props.document.result.hasProfileFields)
const profileLabel = computed(() => ({
    'peppol-bis-billing-3.0': 'Peppol BIS Billing 3.0',
    'xrechnung-3.0': 'XRechnung 3.0',
    'xrechnung-3.0-extension': 'XRechnung 3.0 Extension',
    'zugferd-2.5.2-en16931': 'ZUGFeRD 2.5.2 · EN16931',
    'zugferd-2.5.2-extended': 'ZUGFeRD 2.5.2 · EXTENDED'
})[props.document.result.resolvedProfile || props.document.config.profile])
const workspace = ref(null)
const dragging = ref(false)
const saveDialogOpen = ref(false)
const saveFilename = ref('')
const normalizedFilename = computed(() => {
    const name = saveFilename.value.trim()
    return /\.xml$/i.test(name) ? name : `${name}.xml`
})
const validFilename = computed(() => {
    const name = saveFilename.value.trim()
    if (!name || name === '.' || name === '..' || /[<>:"/\\|?*\x00-\x1f]/.test(name)) {
        return false
    }
    if (name.endsWith('.') || /^(con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\.|$)/i.test(name)) {
        return false
    }
    return normalizedFilename.value.toLowerCase() !== '.xml'
})

function openSaveDialog() {
    if (!props.document.config.attachment || props.document.busy) {
        return
    }
    const name = props.document.config.attachment.filename.split(/[\\/]/).pop() || 'invoice.xml'
    saveFilename.value = name.replace(/[<>:"/\\|?*\x00-\x1f]/g, '_')
    saveDialogOpen.value = true
}

function confirmSave() {
    if (!validFilename.value || props.document.busy) {
        return
    }
    saveDialogOpen.value = false
    emit('save-attachment', normalizedFilename.value)
}

function resize(value) {
    emit('split', Math.max(25, Math.min(75, value)))
}

function startResize(event) {
    if (event.button !== 0) {
        return
    }

    event.currentTarget.setPointerCapture(event.pointerId)
    dragging.value = true
}

function moveResize(event) {
    if (!dragging.value || !workspace.value) {
        return
    }

    const rect = workspace.value.getBoundingClientRect()
    resize((event.clientX - rect.left) / rect.width * 100)
}

function stopResize() {
    dragging.value = false
}
</script>

<template>
    <section class="flex min-h-0 flex-1 flex-col overflow-hidden">
        <div class="flex shrink-0 flex-wrap items-center gap-3 border-b px-4 py-3">
            <div class="min-w-0 flex-1">
                <p class="truncate text-sm font-semibold" :title="document.config.path || document.config.filename">{{ document.config.filename || document.config.path.split(/[\\/]/).pop() }}</p>
                <p class="truncate text-xs text-muted-foreground" :title="document.config.path || undefined">{{ document.config.path || 'Dropped file · Reload to select original file' }}</p>
                <p v-if="document.config.attachment" class="truncate text-xs text-muted-foreground" :title="document.config.attachment.filename">Embedded XML: {{ document.config.attachment.filename }}</p>
            </div>
            <span class="rounded-md border bg-muted/40 px-2 py-1 font-mono text-xs text-muted-foreground" title="Selected model's syntax binding (not a detected syntax release)">{{ document.result.syntax }}</span>
            <span v-if="profileSelected" class="rounded-md border bg-muted/40 px-2 py-1 text-xs text-muted-foreground" :title="document.result.resolvedProfile ? 'Applied ZUGFeRD 2.5.2 / Factur-X 1.09.2 mappings; BT-24 identifies the profile, not the release.' : 'Profile based on EN 16931:2017'">{{ profileLabel }}</span>
            <span v-else-if="document.config.attachment?.declaredProfile" class="rounded-md border bg-muted/40 px-2 py-1 text-xs text-muted-foreground" title="Base-model preview only">{{ document.config.attachment.declaredProfile }} · preview</span>
            <Button v-if="document.config.attachment" variant="outline" size="icon" :disabled="document.busy" title="Save embedded XML" aria-label="Save embedded XML" @click="openSaveDialog">
                <Download class="size-4 shrink-0" aria-hidden="true" />
            </Button>
            <Button variant="outline" :disabled="document.busy" :title="document.config.path ? 'Reload from disk' : 'Select the original file to enable reload from disk'" @click="$emit('reload')">
                <span aria-hidden="true">↻</span> {{ document.busy ? 'Reading…' : 'Reload' }}
            </Button>
        </div>
        <p v-if="document.config.attachment?.warning" role="status" class="shrink-0 break-words border-b bg-amber-50 px-4 py-2 text-xs text-amber-800 dark:bg-amber-950/30 dark:text-amber-300">{{ document.config.attachment.warning }}</p>
        <p v-if="document.savedPath" role="status" class="shrink-0 break-words border-b px-4 py-2 text-xs text-muted-foreground">Saved XML: {{ document.savedPath }}</p>
        <p v-if="document.error" role="alert" class="shrink-0 break-words border-b bg-destructive/5 px-4 py-2 text-sm text-destructive">{{ document.error }}</p>
        <div
            ref="workspace"
            class="grid min-h-0 flex-1 overflow-hidden"
            :class="{ 'select-none': dragging }"
            :style="{ gridTemplateColumns: `minmax(0, ${document.split}fr) 8px minmax(0, ${100 - document.split}fr)` }"
        >
            <InvoiceBrowser
                :result="document.result"
                :show-missing="!document.config.attachment?.partial && document.showMissing"
                :show-missing-optional="!document.config.attachment?.partial && document.showMissingOptional"
                :missing-disabled="Boolean(document.config.attachment?.partial)"
                :merge-lists="document.mergeLists"
                :search="document.search"
                :profile-supported="profileSupported"
                :show-profile="document.showProfile"
                @profile-visibility="$emit('profile-visibility', $event)"
                @highlight="$emit('highlight', $event)"
                @missing="$emit('missing', $event)"
                @missing-optional="$emit('missing-optional', $event)"
                @merge-lists="$emit('merge-lists', $event)"
                @search="$emit('search', $event)"
            />
            <div
                role="separator"
                aria-label="Resize invoice and XML panels"
                aria-orientation="vertical"
                :aria-valuenow="Math.round(document.split)"
                :aria-valuemin="25"
                :aria-valuemax="75"
                tabindex="0"
                class="flex touch-none cursor-col-resize items-center justify-center border-x bg-muted hover:bg-accent focus-visible:outline-ring"
                @pointerdown.prevent="startResize"
                @pointermove="moveResize"
                @pointerup="stopResize"
                @pointercancel="stopResize"
                @lostpointercapture="stopResize"
                @keydown.left.prevent="resize(document.split - 3)"
                @keydown.right.prevent="resize(document.split + 3)"
            >
                <span class="h-8 w-0.5 rounded-full bg-muted-foreground/50" aria-hidden="true" />
            </div>
            <XmlPreview :xml="document.xml" :selected-line="document.selectedLine" :highlight-request="document.highlightRequest" />
        </div>
        <Dialog v-model:open="saveDialogOpen">
            <DialogContent class="sm:max-w-md">
                <DialogHeader>
                    <DialogTitle>Save embedded XML</DialogTitle>
                    <DialogDescription>Choose a filename, then select the destination folder.</DialogDescription>
                </DialogHeader>
                <form class="space-y-4" @submit.prevent="confirmSave">
                    <div class="space-y-2">
                        <label for="save-xml-filename" class="text-sm font-medium">Filename</label>
                        <Input id="save-xml-filename" v-model="saveFilename" autocomplete="off" spellcheck="false" :aria-invalid="!validFilename" aria-describedby="save-xml-filename-hint" />
                        <p id="save-xml-filename-hint" class="text-xs" :class="validFilename ? 'text-muted-foreground' : 'text-destructive'">
                            {{ validFilename ? `Save as: ${normalizedFilename}` : 'Enter a valid filename without path separators or reserved characters.' }}
                        </p>
                    </div>
                    <DialogFooter>
                        <Button type="button" variant="outline" @click="saveDialogOpen = false">Cancel</Button>
                        <Button type="submit" :disabled="!validFilename || document.busy">Choose folder</Button>
                    </DialogFooter>
                </form>
            </DialogContent>
        </Dialog>
    </section>
</template>
