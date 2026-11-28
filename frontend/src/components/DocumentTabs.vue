<script setup>
import { Button } from '@/shadcn/components/ui/button'

defineProps({
    documents: { type: Array, required: true },
    activeId: { type: Number, required: true }
})

defineEmits(['activate', 'add', 'close'])

function filename(path) {
    return path.split(/[\\/]/).pop() || 'New inspection'
}

function tabTitle(path) {
    const characters = Array.from(filename(path))
    return characters.length > 64
        ? `${characters.slice(0, 61).join('')}...`
        : characters.join('')
}
</script>

<template>
    <header class="flex shrink-0 items-center gap-3 border-b bg-muted/40 px-3 pt-2">
        <nav class="flex min-w-0 flex-1 items-end gap-1 overflow-x-auto" aria-label="Open invoices">
            <div
                v-for="document in documents"
                :key="document.id"
                class="flex h-10 min-w-32 shrink-0 items-center rounded-t-lg border border-b-0"
                :class="document.id === activeId ? 'bg-background text-foreground' : 'border-transparent text-muted-foreground hover:bg-muted'"
            >
                <button
                    type="button"
                    class="flex min-w-0 flex-1 items-center gap-2 px-3 py-2 text-left text-xs font-medium focus-visible:outline-ring"
                    :aria-current="document.id === activeId ? 'page' : undefined"
                    :title="document.config.path || document.config.filename || 'New inspection'"
                    @click="$emit('activate', document.id)"
                >
                    <svg class="size-4 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.6" aria-hidden="true">
                        <path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8zM14 2v6h6M8 13h8M8 17h5" />
                    </svg>
                    <span class="truncate">{{ tabTitle(document.config.path || document.config.filename) }}</span>
                    <span v-if="document.busy" class="size-2 shrink-0 animate-pulse rounded-full bg-primary" aria-label="Working" />
                </button>
                <Button variant="ghost" size="icon" class="mr-1 size-6 shrink-0" :aria-label="`Close ${filename(document.config.path || document.config.filename)}`" @click="$emit('close', document.id)">×</Button>
            </div>
            <Button variant="ghost" size="icon" class="mb-1 size-8 shrink-0" aria-label="New inspection tab" title="New inspection" @click="$emit('add')">+</Button>
        </nav>
    </header>
</template>
