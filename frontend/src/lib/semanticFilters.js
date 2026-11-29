const collator = new Intl.Collator('en', { numeric: true })
export const ordered = object => Object.entries(object).sort(([a], [b]) => collator.compare(a, b))

export function isProfileVisible(item, filters) {
    return !item.profileField || filters.showProfile
}

function itemStatus(item, populated, parentAbsent) {
    if (parentAbsent) {
        return 'parent-absent'
    }

    if (populated) {
        return 'populated'
    }

    return item.cardinality.split('..')[0] === '0'
        ? 'missing-optional'
        : 'missing-required'
}

export function termStatus(term, parentAbsent = false) {
    const populated = term.values.some(match => match.value.trim().length > 0)
    return itemStatus(term, populated, parentAbsent)
}

export function groupStatus(group, parentAbsent = false) {
    return itemStatus(group, group.line !== 0, parentAbsent)
}

export function isItemVisible(item, status, filters) {
    if (!isProfileVisible(item, filters)) {
        return false
    }

    const missingFilterActive = filters.showMissing || filters.showMissingOptional

    if (status === 'populated') {
        return !missingFilterActive || filters.mergeLists
    }

    return status === 'missing-required' ? filters.showMissing : filters.showMissingOptional
}

// Scoped Factur-X attributes belong to the exact value occurrence, not
// merely to its containing BG. Other profiles retain their original qualifiers.
export function scopedQualifiers(term, parentAbsent = false) {
    const result = []
    for (const [index, match] of term.values.entries()) {
        for (const qualifier of match.qualifiers || []) {
            if (qualifier.scoped) {
                result.push({ qualifier, status: termStatus(qualifier, parentAbsent || !match.line), index })
            }
        }
    }
    for (const qualifier of term.absentQualifiers || []) {
        result.push({ qualifier, status: termStatus(qualifier, true), index: -1 })
    }
    return result
}

export function hasVisibleQualifier(term, filters, parentAbsent = false) {
    return isProfileVisible(term, filters) && scopedQualifiers(term, parentAbsent)
        .some(entry => isItemVisible(entry.qualifier, entry.status, filters))
}

export function hasVisibleDescendant(content, filters, parentAbsent = false) {
    return Object.values(content.terms).some(term =>
        isItemVisible(term, termStatus(term, parentAbsent), filters)
        || hasVisibleQualifier(term, filters, parentAbsent))
        || Object.values(content.groups).some(instances => instances.some(group => {
            if (!isProfileVisible(group, filters)) {
                return false
            }

            const status = groupStatus(group, parentAbsent)
            return isItemVisible(group, status, filters)
                || hasVisibleDescendant(group, filters, status !== 'populated')
        }))
}

function matchesQuery(id, name, query) {
    if (!query) {
        return true
    }

    // Match the complete identifier suffix, not a numeric prefix.
    if (/^(?:(?:dex|x)-)?\d+(?:-\d+)*$/.test(query)) {
        return id.replace(/^(BT|BG)-/i, '').toLowerCase() === query
    }

    return name.toLowerCase().includes(query)
}

export function collectMatches(content, filters, search) {
    const query = search.trim().toLowerCase()
    const results = []

    function visit(scope, path, key, parentAbsent = false) {
        for (const [id, term] of ordered(scope.terms)) {
            const status = termStatus(term, parentAbsent)
            if (isItemVisible(term, status, filters) && matchesQuery(id, term.name, query)) {
                results.push({ kind: 'term', id, item: term, status, path, key: `${key}/${id}` })
            }
            if (isProfileVisible(term, filters)) {
                for (const { qualifier, status: qualifierStatus, index } of scopedQualifiers(term, parentAbsent)) {
                    if (isItemVisible(qualifier, qualifierStatus, filters) && matchesQuery(qualifier.id, qualifier.name, query)) {
                        const occurrence = term.values.length > 1 ? ` (${index + 1}/${term.values.length})` : ''
                        results.push({ kind: 'term', id: qualifier.id, item: qualifier, status: qualifierStatus,
                            path: [...path, `${id} ${term.name}${occurrence}`], key: `${key}/${id}:${index}/${qualifier.id}` })
                    }
                }
            }
        }

        for (const [id, instances] of ordered(scope.groups)) {
            for (const [index, group] of instances.entries()) {
                if (!isProfileVisible(group, filters)) {
                    continue
                }

                const groupKey = `${key}/${id}:${index}`

                const status = groupStatus(group, parentAbsent)
                if (isItemVisible(group, status, filters) && matchesQuery(id, group.name, query)) {
                    results.push({ kind: 'group', id, item: group, status, index, count: instances.length, path, key: groupKey })
                }

                const occurrence = instances.length > 1 ? ` (${index + 1}/${instances.length})` : ''
                const missing = status !== 'populated' ? ' (not populated)' : ''
                visit(group, [...path, `${id} ${group.name}${occurrence}${missing}`], groupKey, status !== 'populated')
            }
        }
    }

    visit(content, [], '')
    return results
}
