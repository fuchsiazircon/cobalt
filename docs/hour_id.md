# Hour Identifiers in Cobalt 1.1
[go/fx-cobalt-hour-id](http://go/fx-cobalt-hour-id)

| Document       | Info       |
|---------------:|:-----------|
| Last Update    | 2020-06-04 |
| First Proposed | 2020-06-01 |
| Author         | zmbush     |
| Status         | Final      |

Goals
=====

This document seeks to define a notion of an hour_id that can be used in Cobalt 1.1 for the sake of hourly aggregation. This document will focus on the implementation issues that are present in LOCAL, since UTC does not need to support time zone or daylight savings time. Any solution for LOCAL should then work for UTC without issue.

Requirements
============

An hour index needs to

1.  Be a monotonically increasing value for every 60 minute interval in the chosen timezone (Note: this is normally a trivial requirement, but daylight savings time means that a given hour past midnight could be repeated in a day)

2.  Align with day_index (i.e. a new index should start when a day index starts, and end when a day index ends) (Note: this seems like a trivial requirement, however non-standard time zones like India (UTC+5:30) make this not as simple as just using UTC everywhere)

3.  Be easily convertible into a day_index

Why We Need This
================

The primary use case of this hour_id will be in storing and aggregating on device before sending it to the server. The hour_id needs to meet requirement 1 to make backfill possible, since we need to easily be able to determine if one hour_id is before another. The hour_id needs to meet requirement 2 so that we can guarantee that events are never assigned to the wrong day, even if the local timezone uses non-standard time zones. Finally, we need to meet requirement 3 so that we can later assign observations generated for a given hour_id to the appropriate day_index.

Definitions
===========

Time Struct
-----------

To calculate hour id, we make use of the following fields of the ctime struct tm:

### tm_hour

Represents the number of hours since midnight in the current timezone. Has a range of (0-23)

### tm_isdst

Is non-zero when DST is enabled, and zero otherwise. For time zones that don't practice DST (e.g. UTC), this will always be zero.

Methods for calculating hour id
-------------------------------

### Naive Hour Index

The naive hour index can be calculated by taking the current unix timestamp, and dividing it by (3600 seconds/hour). This will always be in UTC. Converting to UTC day index means multiplying by 3600, converting the unix timestamp to a time_t, and using the standard TimeToDayIndex method.

### Convertible Hour Index

This hour index is defined in terms of the day index. With this method, the hour index is: (day_index * 24) + tm_hour. This method can represent Local time in addition to UTC, but may be repeated or skipped on daylight savings time days. Converting back to day index, is as simple as dividing by 24 and truncating.

### DST-Aware Hour Identifier

This hour id forgoes accurately representing the number of hours since the unix epoch, to instead allow duplicate tm_hour values. This method is calculated by: (day_index * 48) + (tm_hour * 2) + (tm_isdst ? 0 : 1). With this method, DST hours are always even, and non-DST hours are always odd, thus avoiding any collision. A DST 'fall back' could then have the sequence of hours: 24, 26, 28, 29, 31, 33 and a DST 'spring forward' could have the sequence of hours: 25, 27, 29, 32, 34, 36. In both cases, the index increases every hour, usually by 2, but sometimes by less.

This hour index can be converted back to a day index by dividing by 48 and truncating.

Proposed Solution
=================

Use DST-aware hour identifier
=============================

This solution easily solves both the DST and fractional timezone problems, without increasing the complexity of the protobuf. This identifier does not have the downsides of the other two hour identification methods, at the cost of its value not increasing by 1 every hour. This is fine, because we don't actually care about the value of the identifier as long as it still meets the requirements, which this does.

Alternatives Considered
=======================

Store using naive hour index
----------------------------

The logic behind this solution is that we could always index local aggregates by the naive hour index. This would easily solve the timezone issue, as converting from UTC to LOCAL time works for whole numbered time zones. This solution, however, doesn't meet requirement 2, for example: places like French Polynesia (UTC-9:30), India (UTC+5:30), or Nepal (UTC+5:45), for which 1 UTC hour, is split between 2 different LOCAL hours cannot be properly supported in this solution.

Store using (Convertible Hour Index, is_dst) pairs
--------------------------------------------------

This solution solves the DST problem by indexing the local aggregates on a tuple, instead of just the hour index. On days where an hour index is repeated, it will happen once as (index, 0) and the second time as (index, 1), and they will remain separate. This method also naturally supports fractional timezones. The downside of this solution is a more complex representation of the keys, which make encoding into protobuf more complicated. It also fails to support requirement 1, since strictly ordering these tuples is non-trivial.
