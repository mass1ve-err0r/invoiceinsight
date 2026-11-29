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

export function hasVisibleDescendant(content, filters, parentAbsent = false) {
    return Object.values(content.terms).some(term =>
        isItemVisible(term, termStatus(term, parentAbsent), filters))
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
    if (/^(?:dex-)?\d+(?:-\d+)*$/.test(query)) {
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
