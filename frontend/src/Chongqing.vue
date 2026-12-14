<template>
  <svg viewBox="0 0 420 154" preserveAspectRatio="none" aria-hidden="true">
    <defs>
      <linearGradient id="sky" x2=".85" y2="1">
        <stop stop-color="#f3fcf7"/><stop offset=".59" stop-color="#d9f6e9"/><stop offset="1" stop-color="#b8eada"/>
      </linearGradient>
      <linearGradient id="train-body" x2="0" y2="1">
        <stop stop-color="#fff"/><stop offset=".7" stop-color="#effffb"/><stop offset="1" stop-color="#a3dcd2"/>
      </linearGradient>
      <linearGradient id="valley">
        <stop stop-color="#f5fcf7"/><stop offset=".72" stop-color="#f5fcf7" stop-opacity=".87"/><stop offset="1" stop-color="#f5fcf7" stop-opacity="0"/>
      </linearGradient>
      <pattern id="windows" width="10" height="11" patternUnits="userSpaceOnUse">
        <rect width="8" height="10" rx="1" fill="#155360"/>
        <path d="M4 0h4L3 10H0Z" fill="#4b9293"/>
      </pattern>
    </defs>
    <path fill="url(#sky)" d="M0 0h420v154H0z"/>
    <circle cx="307" cy="48" r="24" fill="#ffcf82"/>
    <path fill="#fff" opacity=".83" d="M179 39q2-6 10-5 5-14 18-5 8-5 13 6 8-1 10 4zM269 62q4-8 13-7 12-15 23 0 11-2 16 7zM371 20q2-7 11-6 5-9 14-3 9-5 15 5l9 4z"/>
    <path fill="#a7e1d0" d="M0 120Q60 87 116 102T226 88Q255 62 280 74T315 70Q348 42 368 60T420 46V154H0Z"/>
    <path fill="#7bcbbd" d="M0 116Q60 79 134 121L202 105Q243 80 269 92T334 82L420 64V154H0Z"/>
    <g fill="#68bcae">
      <path d="M213 135V92h5V65h8v32h4V77h12v37h9V94h24v32h44V68h5V54h8v54h44V64h8V43h9v46h5V59h13v51h9v34Z"/>
      <path fill="#409e94" d="M315 109l-2-49 10-4 6 51 4-71 10-5 3 69 7-76 11 5-2 66 12-54 11 4-11 62z"/>
      <path fill="#196f71" d="m342 31 5 6v64h-6zm14-7 4-2 6 5-6 68h-5zm27 21 5 3-10 60h-7z"/>
      <path d="M310 55q38-3 85 7l-3 8q-40-10-80-8z" fill="#258b83"/>
      <path d="M310 55q38-3 85 7M313 59q39-3 78 7" fill="none" stroke="#e1fff3" stroke-width="2"/>
    </g>
    <path d="M0 126q42-25 108-10t106 3q35-8 71 0h135v35H0Z" fill="#b9eee2"/>
    <g fill="none" stroke="#ed815e">
      <path d="M164 125q76-21 98-58 32 34 105 36M197 120v-6m10 4v-9m10 8v-12m10 10v-16m10 14V93m11 19V84m24 23V78m10 28V84m10 19V89m10 11v-7"/>
      <path d="M159 125l185-27m-86 16V65h7v48m-7-34h7m-7 13h7" stroke-width="3"/>
    </g>
    <path fill="#40ad93" d="M0 150q65-35 120-19l30 10-63 13H0zm314-6q16-31 53-36 28-33 53-18v78H310z"/>
    <path fill="#0c8370" d="M344 154q8-41 36-43 15-21 40-24v67zM0 132q47-11 84 22H0z"/>
    <path fill="url(#valley)" d="M0 0h275v115Q152 131 0 126Z"/>
    <g fill="none" stroke="#409a8e" stroke-linecap="round" stroke-width="1.6">
      <path d="M238 42q4-2 7 3 1-5 5-5m4-12q5-1 8 3 1-6 7-7m4 15q3 0 5 3 0-4 5-5"/>
    </g>
    <path d="M177 160Q317 125 431 93" fill="none" stroke="#116558" stroke-width="10"/>
    <path d="M177 156Q317 121 431 89" fill="none" stroke="#87d3be" stroke-width="4"/>
    <path fill="#1b706a" d="M293 131h16l-4 8v15h-8v-15zm87-22h19l-6 9v36h-8v-36z"/>
    <!-- A straddle-beam train descending towards the river -->
    <g transform="translate(257 114) skewY(-15)">
      <path fill="#145959" d="M5 23h177v6H5z"/>
      <path fill="url(#train-body)" stroke="#1a7973" d="M0 19 5 6Q7 0 15 0h162v25H6Q-2 25 0 19Z"/>
      <path fill="#008772" d="M2 15h175v6H0Z"/>
      <path fill="#124b55" d="M3 14 7 5q1-2 5-2h18l-4 11Z"/>
      <path fill="#609fa2" d="M8 12l3-8h11l-4 8z"/>
      <rect x="32" y="4" width="145" height="10" fill="#175460"/>
      <rect x="32" y="4" width="145" height="10" fill="url(#windows)"/>
      <path stroke="#1c6a66" stroke-width="3" d="M87 0v25m55-25v25"/>
      <path stroke="#94ccc6" d="M50 4v19h10V4m50 0v19h10V4"/>
      <path stroke="#fcffdb" stroke-width="2.5" stroke-linecap="round" d="M4 18h3m10 0h4"/>
    </g>
    <path fill="#299c81" d="M157 154q7-8 15-7 5-13 16-6 7-5 12 3 14-13 23 10zm193 0q5-16 17-13 6-14 22-10 11-16 31-10v33Z"/>
    <path fill="#03695b" d="M367 154q5-9 16-6 9-15 19-8 6-15 18-14v28Z"/>
  </svg>
</template>
