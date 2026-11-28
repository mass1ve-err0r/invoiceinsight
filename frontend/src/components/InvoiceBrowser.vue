<script setup>
import SemanticContent from '@/components/SemanticContent.vue'
import TermValues from '@/components/TermValues.vue'

defineProps({
    result: { type: Object, required: true },
    showMissing: { type: Boolean, default: false }
})

defineEmits(['highlight', 'missing'])
</script>

<template>
    <section class="flex min-h-0 min-w-0 flex-col overflow-hidden bg-muted/20">
        <div class="flex shrink-0 flex-wrap items-center justify-between gap-2 border-b bg-background px-4 py-3">
            <div>
                <h2 class="text-sm font-semibold">Invoice insights</h2>
                <p class="mt-0.5 text-xs text-muted-foreground">Business terms &amp; groups</p>
            </div>
            <label class="flex cursor-pointer items-center gap-2 text-xs text-muted-foreground">
                <input type="checkbox" class="size-3.5 accent-primary" :checked="showMissing" @change="$emit('missing', $event.target.checked)" />
                Show missing terms
            </label>
        </div>
        <div class="min-h-0 flex-1 overflow-auto p-4">
            <SemanticContent :content="result" :show-missing="showMissing" @highlight="$emit('highlight', $event)" />
            <details v-if="result.unassigned.length" class="mt-4 rounded-lg border border-amber-500/40 bg-card">
                <summary class="cursor-pointer px-3 py-3 text-sm font-semibold">Mapping diagnostics · {{ result.unassigned.length }}</summary>
                <div class="space-y-3 border-t p-3">
                    <div v-for="(entry, index) in result.unassigned" :key="index" class="space-y-2 rounded-md border p-3">
                        <p class="text-xs font-medium">{{ entry.id }} · {{ entry.name }}</p>
                        <p class="text-xs text-muted-foreground">{{ entry.reason }}</p>
                        <TermValues :values="[entry.match]" @highlight="$emit('highlight', $event)" />
                    </div>
                </div>
            </details>
        </div>
    </section>
</template>
