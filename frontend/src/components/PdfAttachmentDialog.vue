<script setup>
import { computed, ref } from 'vue'
import { FileCode, File } from 'lucide-vue-next'
import { Button } from '@/shadcn/components/ui/button'
import {
    Dialog, DialogContent, DialogDescription, DialogFooter, DialogHeader, DialogTitle
} from '@/shadcn/components/ui/dialog'

const props = defineProps({ attachments: { type: Array, required: true } })
const emit = defineEmits(['select', 'cancel'])
const selected = ref(props.attachments.findIndex(attachment => attachment.selectable))
const canInspect = computed(() => Boolean(props.attachments[selected.value]?.selectable))
const profileLabels = {
    'none': 'EN 16931 base',
    'zugferd-2.5.2-en16931': 'ZUGFeRD 2.5.2 · EN16931',
    'zugferd-2.5.2-extended': 'ZUGFeRD 2.5.2 · EXTENDED',
    'xrechnung-3.0': 'XRechnung 3.0',
    'xrechnung-3.0-extension': 'XRechnung 3.0 Extension',
    'peppol-bis-billing-3.0': 'Peppol BIS Billing 3.0'
}

function attachmentLabel(attachment) {
    if (!attachment.selectable) {
        return attachment.reason
    }
    return attachment.declaredProfile
        ? `${attachment.declaredProfile} · base-model preview`
        : profileLabels[attachment.profile] || attachment.profile
}
</script>

<template>
    <Dialog :open="true" @update:open="value => { if (!value) emit('cancel') }">
        <DialogContent class="sm:max-w-lg">
            <DialogHeader>
                <DialogTitle>Select invoice attachment</DialogTitle>
                <DialogDescription>This PDF contains {{ attachments.length }} attachments. Select the invoice XML to inspect. Factur-X profiles are resolved from BT-24 using the 2.5.2 mappings.</DialogDescription>
            </DialogHeader>
            <div class="max-h-72 space-y-2 overflow-y-auto p-1" role="group" aria-label="PDF attachments">
                <button
                    v-for="(attachment, index) in attachments"
                    :key="index"
                    type="button"
                    :disabled="!attachment.selectable"
                    :aria-pressed="selected === index"
                    class="flex w-full items-center gap-3 rounded-lg border p-3 text-left text-sm transition-colors disabled:cursor-not-allowed disabled:opacity-50"
                    :class="selected === index ? 'border-primary bg-muted' : 'hover:bg-muted/50'"
                    @click="selected = index"
                >
                    <component :is="attachment.selectable ? FileCode : File" class="size-5 shrink-0 text-muted-foreground" aria-hidden="true" />
                    <span class="min-w-0 flex-1">
                        <span class="block break-all font-medium">{{ attachment.filename }}</span>
                        <span class="block text-xs text-muted-foreground">{{ attachmentLabel(attachment) }}</span>
                    </span>
                    <span class="shrink-0 text-xs text-muted-foreground">{{ Math.ceil(attachment.size / 1024) }} KiB</span>
                </button>
            </div>
            <DialogFooter>
                <Button variant="outline" @click="emit('cancel')">Cancel</Button>
                <Button :disabled="!canInspect" @click="emit('select', selected)">Inspect XML</Button>
            </DialogFooter>
        </DialogContent>
    </Dialog>
</template>
