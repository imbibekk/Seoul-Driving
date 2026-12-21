"""Documented commissioning dates newer than the lane and sign surveys.

Keep the old survey as measured. Only suppress conflicting advisory costs.
This does not create roads, cancel OSM access controls, assign individual
lanes, or assume the maximum published corridor width applies everywhere.
"""

OPENINGS = {
    1483: dict(name='개봉1동사거리', site=1483,
               movement='left', approaches='all', effective_month='2026-02',
               reported='2026-04-29', publisher='서울특별시',
               source='https://www.seoul.go.kr/news/news_report.do?nttNo=457104',
               note='Seoul reports left turns opened on all approaches in February 2026. '
                    'The older lane links and proximity signs do not show that opening.'),
}
