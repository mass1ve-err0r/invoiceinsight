<script setup>
import { ref } from 'vue'
import SemanticContent from '@/components/SemanticContent.vue'

const props = defineProps({
    id: { type: String, required: true },
    group: { type: Object, required: true },
    index: { type: Number, required: true },
    count: { type: Number, required: true },
    depth: { type: Number, required: true },
    showMissing: { type: Boolean, default: false },
    showMissingOptional: { type: Boolean, default: false },
    showProfile: { type: Boolean, default: false }
})

defineEmits(['highlight'])

const expanded = ref(props.depth === 0 && props.count === 1 && props.group.line !== 0)
</script>

<template>
    <details class="group min-w-0 overflow-hidden rounded-lg border bg-card text-card-foreground" :class="group.line === 0 ? 'border-red-300 dark:border-red-900' : ''" :open="expanded" @toggle="expanded = $event.target.open">
        <summary class="flex cursor-pointer list-none items-center gap-2 bg-muted/40 px-3 py-3 hover:bg-muted/70 [&::-webkit-details-marker]:hidden">
            <span class="shrink-0 text-muted-foreground transition-transform group-open:rotate-90" aria-hidden="true">›</span>
            <div class="min-w-0 flex-1">
                <div class="flex flex-wrap items-center gap-x-2 gap-y-1">
                    <span class="font-mono text-xs font-medium" :class="group.line === 0 ? 'text-red-600 dark:text-red-400' : 'text-muted-foreground'">{{ id }}</span>
                    <span v-if="count > 1" class="rounded bg-background px-1.5 py-0.5 text-[10px] text-muted-foreground">{{ index + 1 }} / {{ count }}</span>
                </div>
                <p class="break-words text-sm font-semibold">{{ group.name }}</p>
                <p v-if="group.line === 0" class="text-xs italic text-muted-foreground">Not populated</p>
            </div>
            <div class="flex shrink-0 flex-wrap items-center justify-end gap-1">
                <span v-if="group.baseCardinality" class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground line-through" title="Original EN 16931 cardinality">EN16931: {{ group.baseCardinality }}</span>
                <span class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground" :title="group.baseCardinality ? 'Effective profile cardinality' : 'Cardinality'">{{ group.cardinality }}</span>
            </div>
        </summary>
        <div v-if="expanded" class="border-t p-2">
            <SemanticContent :content="group" :show-missing="showMissing" :show-missing-optional="showMissingOptional" :show-profile="showProfile" :depth="depth + 1" @highlight="$emit('highlight', $event)" />
        </div>
    </details>
</template>
