<script setup>
import { ref } from 'vue'
import SemanticContent from '@/components/SemanticContent.vue'

const props = defineProps({
    id: { type: String, required: true },
    group: { type: Object, required: true },
    status: { type: String, required: true },
    index: { type: Number, required: true },
    count: { type: Number, required: true },
    depth: { type: Number, required: true },
    showMissing: { type: Boolean, default: false },
    showMissingOptional: { type: Boolean, default: false },
    showProfile: { type: Boolean, default: false },
    summaryOnly: { type: Boolean, default: false },
    contextOnly: { type: Boolean, default: false }
})

defineEmits(['highlight'])

const expanded = ref(props.depth === 0 && props.count === 1 && props.group.line !== 0)
</script>

<template>
    <component :is="summaryOnly ? 'div' : 'details'" class="group min-w-0 overflow-hidden rounded-lg border bg-card text-card-foreground" :class="status === 'parent-absent' ? 'border-orange-300 dark:border-orange-900' : status !== 'populated' ? 'border-red-300 dark:border-red-900' : ''" :open="summaryOnly ? undefined : expanded" @toggle="expanded = $event.target.open">
        <component :is="summaryOnly ? 'div' : 'summary'" class="flex list-none items-center gap-2 bg-muted/40 px-3 py-3 [&::-webkit-details-marker]:hidden" :class="summaryOnly ? '' : 'cursor-pointer hover:bg-muted/70'">
            <span v-if="!summaryOnly" class="shrink-0 text-muted-foreground transition-transform group-open:rotate-90" aria-hidden="true">›</span>
            <div class="min-w-0 flex-1">
                <div class="flex flex-wrap items-center gap-x-2 gap-y-1">
                    <span class="font-mono text-xs font-medium" :class="status === 'parent-absent' ? 'text-orange-700 dark:text-orange-400' : status !== 'populated' ? 'text-red-600 dark:text-red-400' : 'text-muted-foreground'">{{ id }}</span>
                    <span v-if="count > 1" class="rounded bg-background px-1.5 py-0.5 text-[10px] text-muted-foreground">{{ index + 1 }} / {{ count }}</span>
                </div>
                <p class="break-words text-sm font-semibold">{{ group.name }}</p>
                <p v-if="group.structural" class="text-[10px] text-muted-foreground">XML scope</p>
                <p v-if="status === 'parent-absent'" class="text-xs italic text-orange-700 dark:text-orange-400">Absent — parent group missing</p>
                <p v-else-if="status !== 'populated'" class="text-xs italic text-muted-foreground">{{ contextOnly ? 'Not populated · group context' : 'Not populated' }}</p>
            </div>
            <div class="flex shrink-0 flex-wrap items-center justify-end gap-1">
                <span v-if="group.baseCardinality" class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground line-through" :title="group.scoped ? 'ZUGFeRD 2.5.2 EN16931 profile · local XML scope' : 'Original EN 16931 cardinality'">EN16931: {{ group.baseCardinality }}</span>
                <span class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground" :title="group.scoped ? 'Local CII occurrence range in the selected Factur-X profile' : group.baseCardinality ? 'Effective profile cardinality' : 'Cardinality'">{{ group.cardinality }}</span>
            </div>
        </component>
        <div v-if="!summaryOnly && expanded" class="border-t p-2">
            <SemanticContent :content="group" :parent-absent="status !== 'populated'" :show-missing="showMissing" :show-missing-optional="showMissingOptional" :show-profile="showProfile" :depth="depth + 1" @highlight="$emit('highlight', $event)" />
        </div>
    </component>
</template>
