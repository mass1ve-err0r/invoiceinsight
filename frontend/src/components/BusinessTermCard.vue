<script setup>
import TermValues from '@/components/TermValues.vue'

defineProps({
  id: { type: String, required: true },
  term: { type: Object, required: true }
})

defineEmits(['highlight'])
</script>

<template>
  <div
      class="min-w-0 space-y-2 rounded-lg border bg-card p-3 text-card-foreground"
      :class="term.values.length === 0 ? 'border-red-300 dark:border-red-900' : ''"
  >
    <div class="flex min-w-0 items-start justify-between gap-2">
      <div class="min-w-0">
                <span
                    class="mr-2 font-mono text-xs font-medium"
                    :class="term.values.length === 0 ? 'text-red-600 dark:text-red-400' : 'text-[#4169E1]'"
                >{{ id }}</span>
        <span class="break-words text-sm font-medium">{{ term.name }}</span>
      </div>
      <span class="shrink-0 rounded border px-1.5 py-0.5 font-mono text-[10px] text-muted-foreground" :title="'Cardinality: ' + term.cardinality">{{ term.cardinality }}</span>
    </div>
    <TermValues v-if="term.values.length" :values="term.values" @highlight="$emit('highlight', $event)" />
    <p v-else class="text-xs italic text-muted-foreground">Not populated</p>
  </div>
</template>
