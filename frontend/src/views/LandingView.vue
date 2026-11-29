<script setup>
import { ref } from 'vue'
import { ReceiptEuro } from 'lucide-vue-next'
import ProfileSelect from '@/components/ProfileSelect.vue'
import { Button } from '@/shadcn/components/ui/button'
import ModelSelect from '@/components/ModelSelect.vue'

const props = defineProps({
    model: { type: String, required: true },
    profile: { type: String, required: true },
    busy: { type: Boolean, default: false },
    error: { type: String, default: '' }
})

const emit = defineEmits(['open', 'model', 'drop-file', 'profile'])
const dragging = ref(false)

function dragOver(event) {
    const hasFiles = Array.from(event.dataTransfer.types).includes('Files')
    event.dataTransfer.dropEffect = !props.busy && hasFiles ? 'copy' : 'none'
    dragging.value = !props.busy && hasFiles
}

function dragLeave(event) {
    if (!event.currentTarget.contains(event.relatedTarget)) {
        dragging.value = false
    }
}

function dropFile(event) {
    dragging.value = false

    if (!props.busy) {
        emit('drop-file', Array.from(event.dataTransfer.files))
    }
}
</script>

<template>
    <section class="flex min-h-0 flex-1 items-center justify-center overflow-auto bg-muted/20 p-8" @dragover.prevent @drop.prevent>
        <div class="w-full max-w-lg text-center">
            <div class="mx-auto mb-6 flex size-16 shrink-0 items-center justify-center rounded-2xl border bg-background shadow-sm">
                <ReceiptEuro :size="32" :stroke-width="1.5" class="size-8 shrink-0 text-foreground" aria-hidden="true" />
            </div>
            <p class="mb-2 text-xs font-medium uppercase tracking-[0.18em] text-muted-foreground">Invoice workspace</p>
            <h1 class="text-3xl font-semibold tracking-tight">Inspect an e-invoice</h1>
            <p class="mx-auto mt-3 max-w-sm text-sm leading-6 text-muted-foreground">Explore business terms, business groups and the original XML in a single workspace.</p>

            <div class="mt-8 rounded-xl border bg-background p-8 shadow-sm">
                <div
                    class="rounded-lg border border-dashed bg-muted/20 px-4 py-8 transition-colors"
                    :class="{ 'border-primary bg-primary/5': dragging }"
                    @dragover.prevent.stop="dragOver"
                    @dragleave="dragLeave"
                    @drop.prevent.stop="dropFile"
                >
                    <p class="text-sm font-medium">{{ dragging ? 'Drop invoice here' : 'Drag and drop an invoice' }}</p>
                    <p class="mt-1 text-xs text-muted-foreground">XML (UBL / CII) or hybrid PDF (ZUGFeRD / Factur-X)</p>
                    <Button class="mt-5" :disabled="busy" @click="$emit('open')">
                        {{ busy ? 'Opening invoice…' : 'Open invoice' }}
                    </Button>
                </div>
                <div class="mt-5 flex justify-center">
                    <ModelSelect :model="model" :disabled="busy || profile !== 'none'" @change="$emit('model', $event)" />
                </div>
                <div class="mt-3 flex justify-center">
                    <ProfileSelect :profile="profile" :disabled="busy" @change="$emit('profile', $event)" />
                </div>
                <p v-if="error" role="alert" class="mt-4 break-words text-left text-sm text-destructive">{{ error }}</p>
            </div>
            <p class="mt-5 text-xs text-muted-foreground">Processed locally. Your invoice never leaves this application.</p>
        </div>
    </section>
</template>
