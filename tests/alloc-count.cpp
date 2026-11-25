// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Replaces the global operator new/delete in every test program to count live allocations, so
// run_tests() (test.hpp) can fail a test that leaks memory on any compiler, MSVC included.
// Linked into each test executable (tests/CMakeLists.txt), never into the plugin.
#include "alloc-count.hpp"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace {
std::atomic<long long> g_live{0};
std::atomic<long long> g_total{0};

void *count_alloc(std::size_t n)
{
	void *p = std::malloc(n ? n : 1);
	if (p) {
		g_live.fetch_add(1, std::memory_order_relaxed);
		g_total.fetch_add(1, std::memory_order_relaxed);
	}
	return p;
}

void count_free(void *p) noexcept
{
	if (p) {
		g_live.fetch_sub(1, std::memory_order_relaxed);
		std::free(p);
	}
}

// Aligned blocks: the pointer malloc returned is stored just before the aligned block.
void *count_alloc_aligned(std::size_t n, std::size_t align)
{
	if (align < sizeof(void *))
		align = sizeof(void *);
	void *raw = std::malloc(n + align + sizeof(void *));
	if (!raw)
		return nullptr;
	std::uintptr_t start = reinterpret_cast<std::uintptr_t>(raw) + sizeof(void *);
	std::uintptr_t aligned = (start + align - 1) & ~(std::uintptr_t)(align - 1);
	reinterpret_cast<void **>(aligned)[-1] = raw;
	g_live.fetch_add(1, std::memory_order_relaxed);
	g_total.fetch_add(1, std::memory_order_relaxed);
	return reinterpret_cast<void *>(aligned);
}

void count_free_aligned(void *p) noexcept
{
	if (p) {
		g_live.fetch_sub(1, std::memory_order_relaxed);
		std::free(reinterpret_cast<void **>(p)[-1]);
	}
}
} // namespace

namespace alloc_count {
long long live()
{
	return g_live.load();
}
long long total()
{
	return g_total.load();
}
} // namespace alloc_count

void *operator new(std::size_t n)
{
	if (void *p = count_alloc(n))
		return p;
	throw std::bad_alloc();
}
void *operator new[](std::size_t n)
{
	return operator new(n);
}
void *operator new(std::size_t n, const std::nothrow_t &) noexcept
{
	return count_alloc(n);
}
void *operator new[](std::size_t n, const std::nothrow_t &) noexcept
{
	return count_alloc(n);
}
void operator delete(void *p) noexcept
{
	count_free(p);
}
void operator delete[](void *p) noexcept
{
	count_free(p);
}
void operator delete(void *p, std::size_t) noexcept
{
	count_free(p);
}
void operator delete[](void *p, std::size_t) noexcept
{
	count_free(p);
}
void operator delete(void *p, const std::nothrow_t &) noexcept
{
	count_free(p);
}
void operator delete[](void *p, const std::nothrow_t &) noexcept
{
	count_free(p);
}

void *operator new(std::size_t n, std::align_val_t a)
{
	if (void *p = count_alloc_aligned(n, (std::size_t)a))
		return p;
	throw std::bad_alloc();
}
void *operator new[](std::size_t n, std::align_val_t a)
{
	return operator new(n, a);
}
void *operator new(std::size_t n, std::align_val_t a, const std::nothrow_t &) noexcept
{
	return count_alloc_aligned(n, (std::size_t)a);
}
void *operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t &) noexcept
{
	return count_alloc_aligned(n, (std::size_t)a);
}
void operator delete(void *p, std::align_val_t) noexcept
{
	count_free_aligned(p);
}
void operator delete[](void *p, std::align_val_t) noexcept
{
	count_free_aligned(p);
}
void operator delete(void *p, std::size_t, std::align_val_t) noexcept
{
	count_free_aligned(p);
}
void operator delete[](void *p, std::size_t, std::align_val_t) noexcept
{
	count_free_aligned(p);
}
void operator delete(void *p, std::align_val_t, const std::nothrow_t &) noexcept
{
	count_free_aligned(p);
}
void operator delete[](void *p, std::align_val_t, const std::nothrow_t &) noexcept
{
	count_free_aligned(p);
}
