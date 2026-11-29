<script setup>
import { Checkbox } from '@/shadcn/components/ui/checkbox'
import SemanticContent from '@/components/SemanticContent.vue'
import TermValues from '@/components/TermValues.vue'

defineProps({
    result: { type: Object, required: true },
    showMissing: { type: Boolean, default: false },
    showMissingOptional: { type: Boolean, default: false },
    profileSupported: { type: Boolean, default: false },
    showProfile: { type: Boolean, default: false }
})

defineEmits(['highlight', 'missing', 'missing-optional', 'profile-visibility'])
</script>

<template>
    <section class="flex min-h-0 min-w-0 flex-col overflow-hidden bg-muted/20">
        <div class="flex shrink-0 flex-wrap items-center justify-between gap-2 border-b bg-background px-4 py-3">
            <div>
                <h2 class="text-sm font-semibold">Invoice insights</h2>
                <p class="mt-0.5 text-xs text-muted-foreground">Business terms &amp; groups</p>
            </div>
            <div class="flex flex-col items-start gap-2">
                <div class="flex items-center gap-2 text-xs text-muted-foreground">
                    <Checkbox id="show-missing-items" class="size-3.5" :model-value="showMissing" @update:model-value="$emit('missing', $event === true)" />
                    <label for="show-missing-items" class="cursor-pointer">Show missing items</label>
                </div>
                <div class="flex items-center gap-2 text-xs text-muted-foreground">
                    <Checkbox id="show-missing-optional" class="size-3.5" :model-value="showMissingOptional" @update:model-value="$emit('missing-optional', $event === true)" />
                    <label for="show-missing-optional" class="cursor-pointer">Show optionally missing items</label>
                </div>
                <div v-if="profileSupported" class="flex items-center gap-2 text-xs text-muted-foreground">
                    <Checkbox id="show-profile-fields" class="size-3.5" :model-value="showProfile" @update:model-value="$emit('profile-visibility', $event === true)" />
                    <label for="show-profile-fields" class="cursor-pointer">Show profile fields</label>
                </div>
            </div>
        </div>
        <div class="min-h-0 flex-1 overflow-auto p-4">
            <SemanticContent :content="result" :show-missing="showMissing" :show-missing-optional="showMissingOptional" :show-profile="profileSupported && showProfile" @highlight="$emit('highlight', $event)" />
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
