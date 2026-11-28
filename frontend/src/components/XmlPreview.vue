<script setup>
import { computed, nextTick, onMounted, ref, watch } from 'vue'

const props = defineProps({
    xml: { type: String, required: true },
    selectedLine: { type: Number, default: null },
    highlightRequest: { type: Number, required: true }
})

const viewport = ref(null)
const lines = computed(() => props.xml.split(/\r\n|\n|\r/))

async function revealSelection() {
    await nextTick()

    if (!viewport.value || !props.selectedLine) {
        return
    }

    const row = viewport.value.querySelector(`[data-line="${props.selectedLine}"]`)

    if (row) {
        const offset = row.getBoundingClientRect().top - viewport.value.getBoundingClientRect().top
        viewport.value.scrollTo({
            top: viewport.value.scrollTop + offset - (viewport.value.clientHeight - row.clientHeight) / 2,
            behavior: 'auto'
        })
    }
}

watch(() => [props.selectedLine, props.highlightRequest], revealSelection, { flush: 'post' })
watch(() => props.xml, async () => {
    await nextTick()
    if (viewport.value) {
        viewport.value.scrollTop = 0
    }
    await revealSelection()
})
onMounted(revealSelection)
</script>

<template>
    <section class="flex min-h-0 min-w-0 flex-col overflow-hidden bg-background">
        <div class="flex shrink-0 flex-wrap items-center justify-between gap-2 border-b px-4 py-3">
            <div>
                <h2 class="text-sm font-semibold">XML source</h2>
                <p class="mt-0.5 text-xs text-muted-foreground">Original document · Read only</p>
            </div>
            <div class="flex gap-2 text-xs text-muted-foreground">
                <span v-if="selectedLine > 0" class="rounded bg-amber-500/15 px-2 py-1 font-mono text-foreground">Line {{ selectedLine }}</span>
                <span class="px-1 py-1">{{ lines.length }} lines</span>
            </div>
        </div>
        <div ref="viewport" class="min-h-0 flex-1 overflow-auto py-2 font-mono text-xs leading-6">
            <div class="w-max min-w-full">
                <div
                    v-for="(line, index) in lines"
                    :key="index"
                    :data-line="index + 1"
                    class="flex border-l-2"
                    :class="index + 1 === selectedLine ? 'border-amber-500 bg-amber-500/15' : 'border-transparent'"
                >
                    <span class="w-14 shrink-0 select-none border-r pr-3 text-right tabular-nums text-muted-foreground">{{ index + 1 }}</span>
                    <span class="whitespace-pre px-3">{{ line || ' ' }}</span>
                </div>
            </div>
        </div>
    </section>
</template>
