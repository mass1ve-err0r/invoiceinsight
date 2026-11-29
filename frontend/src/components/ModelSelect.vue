<script setup>
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/shadcn/components/ui/select'

defineProps({
    model: { type: String, required: true },
    disabled: { type: Boolean, default: false }
})

const emit = defineEmits(['change'])

const options = [
    { value: 'en16931-2017', label: 'EN 16931:2017' },
    { value: 'en16931-2026', label: 'EN 16931:2026' }
]
</script>

<template>
    <div class="flex shrink-0 items-center gap-2 text-xs text-muted-foreground">
        <span>Semantic model</span>
        <Select :model-value="model" :disabled="disabled" @update:model-value="emit('change', $event)">
            <SelectTrigger class="h-9 w-[220px] bg-background text-foreground" aria-label="Semantic model">
                <SelectValue>{{ options.find(option => option.value === model)?.label || model }}</SelectValue>
            </SelectTrigger>
            <SelectContent position="popper" :side-offset="4">
                <SelectItem v-for="option in options" :key="option.value" :value="option.value" :text-value="option.label">
                    {{ option.label }}
                </SelectItem>
            </SelectContent>
        </Select>
    </div>
</template>
