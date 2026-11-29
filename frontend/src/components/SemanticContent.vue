<script setup>
import { computed } from 'vue'
import BusinessTermCard from '@/components/BusinessTermCard.vue'
import BusinessGroupCard from '@/components/BusinessGroupCard.vue'

const props = defineProps({
    content: { type: Object, required: true },
    showMissing: { type: Boolean, default: false },
    showMissingOptional: { type: Boolean, default: false },
    showProfile: { type: Boolean, default: false },
    depth: { type: Number, default: 0 }
})

defineEmits(['highlight'])

const collator = new Intl.Collator('en', { numeric: true })
const ordered = object => Object.entries(object).sort(([a], [b]) => collator.compare(a, b))
function isVisible(item, populated) {
    if (item.profileField && !props.showProfile) {
        return false
    }

    if (populated) {
        return true
    }

    // Only the effective cardinality determines which missing filter applies.
    const minimum = item.cardinality.split('..')[0]

    return (minimum === '1' && props.showMissing)
        || (minimum === '0' && props.showMissingOptional)
}

const terms = computed(() => ordered(props.content.terms).filter(([, term]) => isVisible(term, term.values.length > 0)))
const groups = computed(() => ordered(props.content.groups).map(([id, instances]) => [id, instances.filter(group => isVisible(group, group.line !== 0))]).filter(([, instances]) => instances.length > 0))
</script>

<template>
    <div class="min-w-0 space-y-2">
        <BusinessTermCard
            v-for="[id, term] in terms"
            :id="id"
            :key="id"
            :term="term"
            @highlight="$emit('highlight', $event)"
        />
        <template v-for="[id, instances] in groups" :key="id">
            <BusinessGroupCard
                v-for="(group, index) in instances"
                :id="id"
                :key="`${id}-${index}`"
                :group="group"
                :index="index"
                :count="instances.length"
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
