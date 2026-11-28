<script setup>
import { computed } from 'vue'
import BusinessTermCard from '@/components/BusinessTermCard.vue'
import BusinessGroupCard from '@/components/BusinessGroupCard.vue'

const props = defineProps({
    content: { type: Object, required: true },
    showMissing: { type: Boolean, default: false },
    depth: { type: Number, default: 0 }
})

defineEmits(['highlight'])

const collator = new Intl.Collator('en', { numeric: true })
const ordered = object => Object.entries(object).sort(([a], [b]) => collator.compare(a, b))
const terms = computed(() => ordered(props.content.terms).filter(([, term]) => props.showMissing || term.values.length > 0))
const groups = computed(() => ordered(props.content.groups))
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
                @highlight="$emit('highlight', $event)"
            />
        </template>
        <p v-if="!terms.length && !groups.length" class="px-2 py-3 text-xs text-muted-foreground">No {{ showMissing ? 'supported' : 'populated' }} terms in this group.</p>
    </div>
</template>
