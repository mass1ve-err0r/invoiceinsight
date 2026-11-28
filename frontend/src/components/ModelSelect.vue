<script setup>
import {
  Select,
  SelectContent,
  SelectItem,
  SelectTrigger,
  SelectValue
} from '@/shadcn/components/ui/select'

defineProps({
  model: { type: String, required: true },
  disabled: { type: Boolean, default: false }
})

const emit = defineEmits(['change'])
</script>

<template>
  <div class="flex shrink-0 items-center gap-2 text-xs text-muted-foreground">
    <span>Semantic model</span>

    <Select
        :model-value="model"
        :disabled="disabled"
        @update:model-value="emit('change', $event)"
    >
      <SelectTrigger
          class="h-9 w-[160px]"
          aria-label="Semantic model"
      >
        <SelectValue />
      </SelectTrigger>

      <SelectContent>
        <SelectItem value="en16931-2017">
          EN 16931:2017
        </SelectItem>

        <SelectItem value="en16931-2026">
          EN 16931:2026
        </SelectItem>
      </SelectContent>
    </Select>
  </div>
</template>