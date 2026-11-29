<script setup>
import { computed } from 'vue'
import BusinessTermCard from '@/components/BusinessTermCard.vue'
import BusinessGroupCard from '@/components/BusinessGroupCard.vue'
import { ordered, isProfileVisible, isItemVisible, hasVisibleDescendant, hasVisibleQualifier, termStatus, groupStatus } from '@/lib/semanticFilters'

const props = defineProps({
    content: { type: Object, required: true },
    showMissing: { type: Boolean, default: false },
    showMissingOptional: { type: Boolean, default: false },
    showProfile: { type: Boolean, default: false },
    depth: { type: Number, default: 0 },
    parentAbsent: { type: Boolean, default: false }
})

defineEmits(['highlight'])

// This component renders the normal grouped view, including additive filters.
const filters = computed(() => ({
    showMissing: props.showMissing,
    showMissingOptional: props.showMissingOptional,
    showProfile: props.showProfile,
    mergeLists: true
}))

const terms = computed(() => ordered(props.content.terms)
    .map(([id, term]) => ({ id, term, status: termStatus(term, props.parentAbsent) }))
    .map(entry => ({ ...entry, visible: isItemVisible(entry.term, entry.status, filters.value) }))
    .filter(entry => entry.visible || hasVisibleQualifier(entry.term, filters.value, props.parentAbsent)))

const groups = computed(() => ordered(props.content.groups)
    .map(([id, instances]) => [id, instances.map((group, index) => {
        const status = groupStatus(group, props.parentAbsent)
        return {
            group,
            index,
            count: instances.length,
            status,
            visible: isItemVisible(group, status, filters.value)
        }
    }).filter(entry => isProfileVisible(entry.group, filters.value)
        && (entry.visible || hasVisibleDescendant(entry.group, filters.value, entry.status !== 'populated')))])
    .filter(([, instances]) => instances.length > 0))
</script>

<template>
    <div class="min-w-0 space-y-2">
        <BusinessTermCard
            v-for="entry in terms"
            :id="entry.id"
            :key="entry.id"
            :term="entry.term"
            :status="entry.status"
            :filters="filters"
            :context-only="!entry.visible"
            @highlight="$emit('highlight', $event)"
        />
        <template v-for="[id, instances] in groups" :key="id">
            <BusinessGroupCard
                v-for="entry in instances"
                :id="id"
                :key="`${id}-${entry.index}`"
                :group="entry.group"
                :status="entry.status"
                :index="entry.index"
                :count="entry.count"
                :context-only="!entry.visible"
                :depth="depth"
                :show-missing="showMissing"
                :show-missing-optional="showMissingOptional"
                :show-profile="showProfile"
                @highlight="$emit('highlight', $event)"
            />
        </template>
        <p v-if="!terms.length && !groups.length" class="px-2 py-3 text-xs text-muted-foreground">No {{ showMissing || showMissingOptional ? 'visible' : 'populated' }} terms in this group.</p>
    </div>
</template>
