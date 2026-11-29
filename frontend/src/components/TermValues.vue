<script setup>
import { Button } from '@/shadcn/components/ui/button'
import { isItemVisible, termStatus } from '@/lib/semanticFilters'

defineProps({
    values: { type: Array, required: true },
    filters: { type: Object, default: () => ({}) },
    flat: { type: Boolean, default: false }
})

defineEmits(['highlight'])

function visibleQualifiers(match, filters, flat) {
    return (match.qualifiers || []).filter(qualifier => !qualifier.scoped
        || (!flat && isItemVisible(qualifier, termStatus(qualifier, !match.line), filters)))
}
</script>

<template>
    <div v-for="(match, index) in values" :key="index" class="min-w-0 space-y-2">
        <div class="flex min-w-0 items-start gap-2 rounded-md bg-muted/50 px-3 py-2">
            <span class="min-w-0 flex-1 whitespace-pre-wrap break-words font-mono text-xs leading-5">{{ match.value === '' ? '(empty value)' : match.value }}</span>
            <Button
                variant="ghost"
                size="sm"
                class="h-7 shrink-0 gap-1 px-2 text-xs text-muted-foreground"
                :disabled="!(match.line > 0)"
                :title="`Highlight XML line ${match.line}`"
                :aria-label="`Highlight XML line ${match.line}`"
                @click="$emit('highlight', match.line)"
            >
                <span v-if="match.line > 0">L{{ match.line }}</span>
                <span aria-hidden="true">→</span>
            </Button>
        </div>
        <div v-if="visibleQualifiers(match, filters, flat).length" class="ml-3 space-y-2 border-l pl-3">
            <div v-for="qualifier in visibleQualifiers(match, filters, flat)" :key="qualifier.id" class="space-y-1"
                :class="qualifier.scoped && termStatus(qualifier) !== 'populated' ? 'rounded border border-red-300 p-2 dark:border-red-900' : ''">
                <p class="flex flex-wrap items-center gap-1 text-xs text-muted-foreground"><span class="font-mono">{{ qualifier.id }}</span> · {{ qualifier.name }}
                    <span v-if="qualifier.baseCardinality" class="rounded border px-1 line-through" title="ZUGFeRD 2.5.2 EN16931 profile · local XML scope">EN16931: {{ qualifier.baseCardinality }}</span>
                    <span v-if="qualifier.scoped" class="rounded border px-1" title="Local CII attribute occurrence range">{{ qualifier.cardinality }}</span>
                </p>
                <TermValues :values="qualifier.values" :filters="filters" :flat="flat" @highlight="$emit('highlight', $event)" />
                <p v-if="qualifier.scoped && termStatus(qualifier) !== 'populated'" class="text-xs italic text-muted-foreground">{{ qualifier.values.length ? 'Empty value' : 'Not populated' }}</p>
            </div>
        </div>
    </div>
</template>
