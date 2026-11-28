<script setup>
import { ref } from 'vue'
import SemanticContent from '@/components/SemanticContent.vue'

const props = defineProps({
    id: { type: String, required: true },
    group: { type: Object, required: true },
    index: { type: Number, required: true },
    count: { type: Number, required: true },
    depth: { type: Number, required: true },
    showMissing: { type: Boolean, default: false }
})

defineEmits(['highlight'])

const expanded = ref(props.depth === 0 && props.count === 1)
</script>

<template>
    <details class="group min-w-0 overflow-hidden rounded-lg border bg-card text-card-foreground" :open="expanded" @toggle="expanded = $event.target.open">
        <summary class="flex cursor-pointer list-none items-center gap-2 bg-muted/40 px-3 py-3 hover:bg-muted/70 [&::-webkit-details-marker]:hidden">
            <span class="shrink-0 text-muted-foreground transition-transform group-open:rotate-90" aria-hidden="true">›</span>
            <div class="min-w-0 flex-1">
                <div class="flex flex-wrap items-center gap-x-2 gap-y-1">
                    <span class="font-mono text-xs font-medium text-muted-foreground">{{ id }}</span>
                    <span v-if="count > 1" class="rounded bg-background px-1.5 py-0.5 text-[10px] text-muted-foreground">{{ index + 1 }} / {{ count }}</span>
                </div>
                <p class="break-words text-sm font-semibold">{{ group.name }}</p>
            </div>
            <span class="shrink-0 rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground">{{ group.cardinality }}</span>
        </summary>
        <div v-if="expanded" class="border-t p-2">
            <SemanticContent :content="group" :show-missing="showMissing" :depth="depth + 1" @highlight="$emit('highlight', $event)" />
        </div>
    </details>
</template>
