<script setup>
import { Button } from '@/shadcn/components/ui/button'

defineProps({
    values: { type: Array, required: true }
})

defineEmits(['highlight'])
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
        <div v-if="match.qualifiers?.length" class="ml-3 space-y-2 border-l pl-3">
            <div v-for="qualifier in match.qualifiers" :key="qualifier.id" class="space-y-1">
                <p class="text-xs text-muted-foreground"><span class="font-mono">{{ qualifier.id }}</span> · {{ qualifier.name }}</p>
                <TermValues :values="qualifier.values" @highlight="$emit('highlight', $event)" />
            </div>
        </div>
    </div>
</template>
