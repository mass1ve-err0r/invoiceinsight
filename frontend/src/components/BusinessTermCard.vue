<script setup>
import TermValues from '@/components/TermValues.vue'

defineProps({
    id: { type: String, required: true },
    term: { type: Object, required: true },
    status: { type: String, required: true }
})

defineEmits(['highlight'])
</script>

<template>
    <div
        class="min-w-0 space-y-2 rounded-lg border bg-card p-3 text-card-foreground"
        :class="status === 'parent-absent' ? 'border-orange-300 dark:border-orange-900' : status !== 'populated' ? 'border-red-300 dark:border-red-900' : ''"
    >
        <div class="flex min-w-0 items-start justify-between gap-2">
            <div class="min-w-0">
                <span
                    class="mr-2 font-mono text-xs font-medium"
                    :class="status === 'parent-absent' ? 'text-orange-700 dark:text-orange-400' : status !== 'populated' ? 'text-red-600 dark:text-red-400' : 'text-[#4169E1]'"
                >{{ id }}</span>
                <span class="break-words text-sm font-medium">{{ term.name }}</span>
            </div>
            <div class="flex shrink-0 flex-wrap items-center justify-end gap-1">
                <span v-if="term.baseCardinality" class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground line-through" title="Original EN 16931 cardinality">EN16931: {{ term.baseCardinality }}</span>
                <span class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground" :title="term.baseCardinality ? 'Effective profile cardinality' : 'Cardinality: ' + term.cardinality">{{ term.cardinality }}</span>
            </div>
        </div>
        <TermValues v-if="term.values.length" :values="term.values" @highlight="$emit('highlight', $event)" />
        <p v-if="status === 'parent-absent'" class="text-xs italic text-orange-700 dark:text-orange-400">Absent — parent group missing</p>
        <p v-else-if="status !== 'populated'" class="text-xs italic text-muted-foreground">{{ term.values.length ? 'Empty value' : 'Not populated' }}</p>
    </div>
</template>
