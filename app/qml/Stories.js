// Bazarish project (c) 2026
.pragma library

const kReady = 0
const kNotFetched = 1
const kFetching = 2
const kPublishing = 3
const kFailed = 4

const kNotBuilt = 1
const kTooLarge = 2
const kNoSeeder = 3
const kNoRoom = 4
const kRefused = 5
const kEvicted = 6
const kInterrupted = 7

function local(story) {
    return !story.video || (story.phase !== kNotFetched && story.phase !== kFetching)
}

function shown(story, inBackground) {
    if (story.mine || !story.video) {
        return true
    }
    return story.phase === kReady || !inBackground
}

function groups(rows, inBackground) {
    const byAuthor = {}
    for (const story of rows) {
        if (!shown(story, inBackground)) {
            continue
        }
        const key = story.mine ? "" : story.author
        if (!byAuthor[key]) {
            byAuthor[key] = {author: story.author, mine: story.mine, stories: [], unseen: false, newest: 0}
        }
        const group = byAuthor[key]
        group.stories.push(story)
        group.unseen = group.unseen || (!story.mine && !story.seen)
        group.newest = Math.max(group.newest, story.sentAt)
    }
    const list = Object.values(byAuthor)
    for (const group of list) {
        group.stories.sort((left, right) => left.sentAt - right.sentAt)
    }
    list.sort((left, right) => {
        if (left.mine !== right.mine) {
            return left.mine ? -1 : 1
        }
        if (left.unseen !== right.unseen) {
            return left.unseen ? -1 : 1
        }
        return right.newest - left.newest
    })
    return list
}

function firstUnseen(group) {
    const at = group.stories.findIndex(story => !story.mine && !story.seen)
    return at < 0 ? 0 : at
}

function key(group) {
    return group.mine ? "" : group.author
}

function withOrder(order, groups) {
    const known = order.slice()
    for (const group of groups) {
        if (known.indexOf(key(group)) < 0) {
            known.push(key(group))
        }
    }
    return known
}

function inOrder(groups, order) {
    return groups.slice().sort((left, right) => order.indexOf(key(left)) - order.indexOf(key(right)))
}
