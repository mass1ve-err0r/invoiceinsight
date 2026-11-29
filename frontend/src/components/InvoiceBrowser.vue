<script setup>
import { computed } from 'vue'
import { Search } from 'lucide-vue-next'
import { Input } from '@/shadcn/components/ui/input'
import BusinessTermCard from '@/components/BusinessTermCard.vue'
import BusinessGroupCard from '@/components/BusinessGroupCard.vue'
import { collectMatches } from '@/lib/semanticFilters'
import { Checkbox } from '@/shadcn/components/ui/checkbox'
import SemanticContent from '@/components/SemanticContent.vue'
import TermValues from '@/components/TermValues.vue'

const props = defineProps({
    result: { type: Object, required: true },
    missingDisabled: { type: Boolean, default: false },
    showMissing: { type: Boolean, default: false },
    showMissingOptional: { type: Boolean, default: false },
    mergeLists: { type: Boolean, default: false },
    search: { type: String, default: '' },
    profileSupported: { type: Boolean, default: false },
    showProfile: { type: Boolean, default: false }
})

defineEmits(['highlight', 'missing', 'missing-optional', 'merge-lists', 'search', 'profile-visibility'])

const filters = computed(() => ({
    showMissing: props.showMissing,
    showMissingOptional: props.showMissingOptional,
    mergeLists: props.mergeLists,
    showProfile: props.profileSupported && props.showProfile
}))

const flatMode = computed(() => Boolean(props.search.trim())
    || (!props.mergeLists && (props.showMissing || props.showMissingOptional)))

const matches = computed(() => flatMode.value
    ? collectMatches(props.result, filters.value, props.search)
    : [])
</script>

<template>
    <section class="flex min-h-0 min-w-0 flex-col overflow-hidden bg-muted/20">
        <div class="shrink-0 space-y-3 border-b bg-background px-4 py-3">
            <div class="relative">
                <Search class="pointer-events-none absolute top-1/2 left-3 size-4 -translate-y-1/2 text-muted-foreground" aria-hidden="true" />
                <Input
                    type="search"
                    class="w-full pl-9"
                    placeholder="Search by name or ID (e.g. 34, DEX-001, X-304)"
                    aria-label="Search business terms and groups"
                    :model-value="search"
                    @update:model-value="$emit('search', String($event ?? ''))"
                />
            </div>
            <div class="flex flex-wrap items-start gap-x-6 gap-y-2">
                <div class="flex flex-col items-start gap-2">
                    <div class="flex items-center gap-2 text-xs text-muted-foreground">
                        <Checkbox id="show-missing-items" class="size-3.5" :disabled="missingDisabled" :model-value="showMissing" @update:model-value="$emit('missing', $event === true)" />
                        <label for="show-missing-items" class="cursor-pointer">Show missing items</label>
                    </div>
                    <div class="flex items-center gap-2 text-xs text-muted-foreground">
                        <Checkbox id="show-missing-optional" class="size-3.5" :disabled="missingDisabled" :model-value="showMissingOptional" @update:model-value="$emit('missing-optional', $event === true)" />
                        <label for="show-missing-optional" class="cursor-pointer">Show optionally missing items</label>
                    </div>
                </div>
                <div class="flex flex-col items-start gap-2">
                    <div class="flex items-center gap-2 text-xs text-muted-foreground">
                        <Checkbox id="merge-lists" class="size-3.5" :disabled="missingDisabled" :model-value="mergeLists" @update:model-value="$emit('merge-lists', $event === true)" />
                        <label for="merge-lists" class="cursor-pointer" title="Include populated items alongside selected missing items">Merge lists</label>
                    </div>
                    <div v-if="profileSupported" class="flex items-center gap-2 text-xs text-muted-foreground">
                        <Checkbox id="show-profile-fields" class="size-3.5" :model-value="showProfile" @update:model-value="$emit('profile-visibility', $event === true)" />
                        <label for="show-profile-fields" class="cursor-pointer">Show profile fields</label>
                    </div>
                </div>
            </div>
        </div>
        <div class="min-h-0 flex-1 overflow-auto p-4">
            <div v-if="flatMode" class="space-y-2">
                <p class="px-1 text-xs text-muted-foreground">{{ matches.length }} {{ matches.length === 1 ? 'result' : 'results' }}</p>
                <div v-for="entry in matches" :key="entry.key" class="space-y-1">
                    <p v-if="entry.path.length" class="break-words px-1 text-[10px] text-muted-foreground">{{ entry.path.join(' › ') }}</p>
                    <BusinessTermCard v-if="entry.kind === 'term'" :id="entry.id" :term="entry.item" :status="entry.status" :filters="filters" :flat="!search.trim()" @highlight="$emit('highlight', $event)" />
                    <BusinessGroupCard v-else :id="entry.id" :group="entry.item" :status="entry.status" :index="entry.index" :count="entry.count" :depth="0" summary-only />
                </div>
                <p v-if="!matches.length" class="px-2 py-3 text-xs text-muted-foreground">No matching business terms or groups.</p>
            </div>
            <SemanticContent v-else :content="result" :show-missing="showMissing" :show-missing-optional="showMissingOptional" :show-profile="profileSupported && showProfile" @highlight="$emit('highlight', $event)" />
            <details v-if="!flatMode && result.unassigned.length" class="mt-4 rounded-lg border border-amber-500/40 bg-card">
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
