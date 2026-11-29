<script setup>
import TermValues from '@/components/TermValues.vue'
import { isItemVisible, termStatus } from '@/lib/semanticFilters'

defineProps({
    id: { type: String, required: true },
    term: { type: Object, required: true },
    status: { type: String, required: true },
    filters: { type: Object, default: () => ({}) },
    flat: { type: Boolean, default: false },
    contextOnly: { type: Boolean, default: false }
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
                <span v-if="term.technical" class="ml-1 text-[10px] text-muted-foreground">XML field</span>
            </div>
            <div class="flex shrink-0 flex-wrap items-center justify-end gap-1">
                <span v-if="term.baseCardinality" class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground line-through" :title="term.scoped ? 'ZUGFeRD 2.5.2 EN16931 profile · local XML scope' : 'Original EN 16931 cardinality'">EN16931: {{ term.baseCardinality }}</span>
                <span class="rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground" :title="term.scoped ? 'Local CII occurrence range in the selected Factur-X profile' : term.baseCardinality ? 'Effective profile cardinality' : 'Cardinality: ' + term.cardinality">{{ term.cardinality }}</span>
            </div>
        </div>
        <TermValues v-if="term.values.length" :values="term.values" :filters="filters" :flat="flat" @highlight="$emit('highlight', $event)" />
        <p v-if="status === 'parent-absent'" class="text-xs italic text-orange-700 dark:text-orange-400">{{ term.scoped && term.id ? 'Absent — parent element missing' : 'Absent — parent group missing' }}</p>
        <p v-else-if="status !== 'populated'" class="text-xs italic text-muted-foreground">{{ contextOnly ? 'Not populated · term context' : term.values.length ? 'Empty value' : 'Not populated' }}</p>
        <template v-if="!flat">
            <BusinessTermCard v-for="qualifier in (term.absentQualifiers || []).filter(q => isItemVisible(q, termStatus(q, true), filters))"
                :key="qualifier.id" :id="qualifier.id" :term="qualifier" status="parent-absent" :filters="filters" @highlight="$emit('highlight', $event)" />
        </template>
    </div>
</template>
