// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QHash>

#include <mutex>
#include <optional>
#include <utility>

/*! \brief The plans of a generator by key (a region, a chunk), each made once and shared between
    the threads that generate, up to a capacity: a full cache starts over.

    A plan is made outside the lock, so planning may ask the cache for other keys; two threads
    making the same plan at once each keep their own, equal one. Plans of the type \a Value are
    found by keys of the type \a Key; \a Value is cheap to copy (a shared pointer or a small
    optional). Thread-safe. */
template <typename Key, typename Value>
class QcPlanCache
{
public:
    /*! Keeps at most \a capacity plans. */
    explicit QcPlanCache(qsizetype capacity)
        : m_capacity(capacity)
    {
    }

    /*! Returns the plan of \a key, made by calling \a make when it is not cached yet. */
    template <typename Make>
    [[nodiscard]] Value get(const Key &key, Make make) const
    {
        if (std::optional<Value> cached = find(key)) {
            return *std::move(cached);
        }
        Value plan = make();
        const std::scoped_lock lock(m_mutex);
        if (m_plans.size() >= m_capacity) {
            m_plans.clear();
        }
        return *m_plans.insert(key, std::move(plan));
    }

    /*! Returns the plan of \a key when it is cached, never making one. */
    [[nodiscard]] std::optional<Value> find(const Key &key) const
    {
        const std::scoped_lock lock(m_mutex);
        const auto it = m_plans.constFind(key);
        return it == m_plans.cend() ? std::nullopt : std::optional<Value>(*it);
    }

private:
    qsizetype m_capacity = 0;
    // Every thread that generates or plans (the server's generation pool, headless tools, the world
    // map preview's worker) hands the plans to the others under this mutex.
    mutable std::mutex m_mutex;
    // NOLINT(qc-member-access): read and written only under m_mutex in get() and find(); an accessor would hide the lock.
    mutable QHash<Key, Value> m_plans;
};
