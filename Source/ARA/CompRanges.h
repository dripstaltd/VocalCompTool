#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

//==============================================================================
/** Plain time-range maths for the ARA comp: no JUCE or ARA types, so it can be unit tested. */
namespace vcara
{
    struct Span
    {
        double start = 0.0, end = 0.0;

        double length() const noexcept               { return end - start; }
        bool isEmpty() const noexcept                { return end - start <= 1.0e-9; }
        bool contains (double t) const noexcept      { return t >= start && t < end; }
        bool overlaps (const Span& o) const noexcept { return start < o.end && o.start < end; }

        bool operator== (const Span& o) const noexcept { return start == o.start && end == o.end; }
        bool operator!= (const Span& o) const noexcept { return ! operator== (o); }
    };

    /** Sorted, non-overlapping spans. */
    using SpanList = std::vector<Span>;

    inline void normalise (SpanList& list)
    {
        list.erase (std::remove_if (list.begin(), list.end(), [] (const Span& s) { return s.isEmpty(); }), list.end());
        std::sort (list.begin(), list.end(), [] (const Span& a, const Span& b) { return a.start < b.start; });

        SpanList merged;

        for (const auto& s : list)
        {
            if (! merged.empty() && s.start <= merged.back().end + 1.0e-9)
                merged.back().end = std::max (merged.back().end, s.end);
            else
                merged.push_back (s);
        }

        list = std::move (merged);
    }

    inline SpanList unite (SpanList list, Span add)
    {
        list.push_back (add);
        normalise (list);
        return list;
    }

    inline SpanList subtract (const SpanList& list, Span cut)
    {
        SpanList result;

        for (const auto& s : list)
        {
            if (! s.overlaps (cut))
            {
                result.push_back (s);
                continue;
            }

            if (s.start < cut.start)
                result.push_back ({ s.start, cut.start });

            if (s.end > cut.end)
                result.push_back ({ cut.end, s.end });
        }

        normalise (result);
        return result;
    }

    inline SpanList intersect (const SpanList& list, Span within)
    {
        SpanList result;

        for (const auto& s : list)
            if (s.overlaps (within))
                result.push_back ({ std::max (s.start, within.start), std::min (s.end, within.end) });

        normalise (result);
        return result;
    }

    /** Parts of `within` not covered by `covered`. */
    inline SpanList complement (const SpanList& covered, Span within)
    {
        SpanList gaps { within };
        normalise (gaps);

        for (const auto& c : covered)
            gaps = subtract (gaps, c);

        return gaps;
    }

    /** Song-time = modification-time + offset (an ARA region without time-stretch). */
    inline SpanList shifted (const SpanList& list, double offset)
    {
        SpanList result;
        result.reserve (list.size());

        for (const auto& s : list)
            result.push_back ({ s.start + offset, s.end + offset });

        return result;
    }

    //==============================================================================
    /** Adds the crossfaded gain of one active span to `gains` (max-combined).

        The span [start, end) in samples fades in over [start - half, start + half] and
        out over [end - half, end + half], so a take ending at t and the next take starting
        at t cross-fade symmetrically around t and their gains always sum to 1.
    */
    inline void accumulateEnvelope (float* gains, int numSamples, int64_t blockStart,
                                    int64_t start, int64_t end, int64_t half)
    {
        if (end <= start)
            return;

        const int64_t from = std::max (blockStart, start - half);
        const int64_t to   = std::min (blockStart + numSamples, end + half);

        const double fadeLen = (double) std::max<int64_t> (1, 2 * half);

        for (int64_t pos = from; pos < to; ++pos)
        {
            double g = 1.0;

            if (half > 0)
            {
                g = std::min (g, std::clamp ((double) (pos - (start - half)) / fadeLen, 0.0, 1.0));
                g = std::min (g, std::clamp ((double) ((end + half) - pos) / fadeLen, 0.0, 1.0));
            }

            auto& dest = gains[pos - blockStart];
            dest = std::max (dest, (float) g);
        }
    }

    //==============================================================================
    /** One coloured block of the finished comp. */
    struct Segment
    {
        Span span;
        int take = -1;
    };

    /** Boundaries of the "bit" around `t`: from the nearest comp edge before t to the nearest after,
        limited to `limit` (usually the clicked take's clip). */
    inline Span bitAround (const std::vector<Segment>& segments, double t, Span limit)
    {
        Span bit = limit;

        for (const auto& seg : segments)
        {
            for (double edge : { seg.span.start, seg.span.end })
            {
                if (edge <= t && edge > bit.start) bit.start = edge;
                if (edge > t && edge < bit.end)    bit.end = edge;
            }
        }

        return bit;
    }

    /** Index of the segment playing at t, or -1 (silence). */
    inline int segmentAt (const std::vector<Segment>& segments, double t)
    {
        for (int i = 0; i < (int) segments.size(); ++i)
            if (segments[(size_t) i].span.contains (t))
                return i;

        return -1;
    }

    /** The nearest comp edge after t (direction > 0) or before t (direction < 0); `fallback` if there is none. */
    inline double nextEdge (const std::vector<Segment>& segments, double t, int direction, double fallback)
    {
        constexpr double tolerance = 1.0e-6;
        double best = fallback;
        bool found = false;

        for (const auto& seg : segments)
        {
            for (double edge : { seg.span.start, seg.span.end })
            {
                const bool ahead = direction > 0 ? edge > t + tolerance : edge < t - tolerance;
                const bool closer = ! found || (direction > 0 ? edge < best : edge > best);

                if (ahead && closer)
                {
                    best = edge;
                    found = true;
                }
            }
        }

        return best;
    }

    /** The comp edge closest to t within `tolerance`, if any. */
    inline bool edgeNear (const std::vector<Segment>& segments, double t, double tolerance, double& edgeOut)
    {
        bool found = false;

        for (const auto& seg : segments)
        {
            for (double edge : { seg.span.start, seg.span.end })
            {
                if (std::abs (edge - t) <= tolerance && (! found || std::abs (edge - t) < std::abs (edgeOut - t)))
                {
                    edgeOut = edge;
                    found = true;
                }
            }
        }

        return found;
    }

    /** Dragging the comp edge at `edge` to `to`: the take on the side that grows takes over `span`
        (take == -1 means silence grows). `to` is kept between the neighbouring edges. */
    struct EdgeMove
    {
        int take = -1;
        Span span;
    };

    inline EdgeMove planEdgeMove (const std::vector<Segment>& segments, double edge, double to)
    {
        constexpr double tolerance = 1.0e-6;
        int left = -1, right = -1;

        for (const auto& seg : segments)
        {
            if (std::abs (seg.span.end - edge) <= tolerance)   left = seg.take;
            if (std::abs (seg.span.start - edge) <= tolerance) right = seg.take;
        }

        const double lo = nextEdge (segments, edge, -1, 0.0);
        const double hi = nextEdge (segments, edge, +1, edge);
        to = std::max (lo, hi > edge ? std::min (to, hi) : to);

        if (to > edge)
            return { left, { edge, to } };

        return { right, { to, edge } };
    }

    /** The next take after `current` (wrapping) for which hasAudio (take) is true, or -1. */
    template <typename HasAudio>
    int cycleTake (int current, int numTakes, int direction, HasAudio&& hasAudio)
    {
        if (numTakes <= 0)
            return -1;

        int take = current;

        for (int i = 0; i < numTakes; ++i)
        {
            take = current < 0 && i == 0 ? (direction > 0 ? 0 : numTakes - 1)
                                         : ((take + (direction > 0 ? 1 : -1)) % numTakes + numTakes) % numTakes;

            if (take != current && hasAudio (take))
                return take;
        }

        return -1;
    }
}
