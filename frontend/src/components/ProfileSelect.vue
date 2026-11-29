<script setup>
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/shadcn/components/ui/select'

defineProps({
    profile: { type: String, required: true },
    disabled: { type: Boolean, default: false }
})

const emit = defineEmits(['change'])

const options = [
    { value: 'none', label: 'None' },
    { value: 'peppol-bis-billing-3.0', label: 'Peppol BIS Billing 3.0' },
    { value: 'xrechnung-3.0', label: 'XRechnung 3.0' },
    { value: 'xrechnung-3.0-extension', label: 'XRechnung 3.0 Extension' },
    { value: 'zugferd-en16931', label: 'ZUGFeRD / Factur-X EN 16931' }
]
</script>

<template>
    <div class="flex shrink-0 items-center gap-2 text-xs text-muted-foreground">
        <span>Semantic profile</span>
        <Select :model-value="profile" :disabled="disabled" @update:model-value="emit('change', $event)">
            <SelectTrigger class="h-9 w-[220px] bg-background text-foreground" aria-label="Semantic profile">
                <SelectValue>{{ options.find(option => option.value === profile)?.label || profile }}</SelectValue>
            </SelectTrigger>
            <SelectContent position="popper" :side-offset="4">
                <SelectItem v-for="option in options" :key="option.value" :value="option.value" :text-value="option.label">
                    {{ option.label }}
                </SelectItem>
            </SelectContent>
        </Select>
    </div>
</template>
