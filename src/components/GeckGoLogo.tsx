import React, { useState } from 'react';

export const GECKGO_LOGO_SRC = '/src/assets/images/geckgo_logo_1798663619361.jpg';

interface GeckGoLogoProps {
  size?: 'xs' | 'sm' | 'md' | 'lg' | 'xl';
  className?: string;
}

const SIZE_CLASSES: Record<NonNullable<GeckGoLogoProps['size']>, string> = {
  xs: 'w-5 h-5 rounded-md',
  sm: 'w-6 h-6 rounded-md',
  md: 'w-10 h-10 rounded-xl',
  lg: 'w-14 h-14 rounded-2xl',
  xl: 'w-24 h-24 rounded-2xl',
};

export const GeckGoLogo: React.FC<GeckGoLogoProps> = ({ size = 'sm', className = '' }) => {
  const [imgFailed, setImgFailed] = useState(false);

  if (imgFailed) {
    return (
      <svg
        viewBox="0 0 128 128"
        className={`${SIZE_CLASSES[size]} shrink-0 ${className}`}
        fill="none"
        aria-label="GeckGo Gecko Logo"
      >
        <rect width="128" height="128" rx="28" fill="#0F172A" />
        <circle cx="64" cy="64" r="46" fill="#1D4ED8" stroke="#F8FAFC" strokeWidth="3.5" />
        <path
          d="M32 48 L48 34 L67 35 L84 44 L93 58 L91 74 L80 86 L61 95 L42 91 L30 78 L27 63 C30 76 41 85 57 86 L74 80 L81 69 L79 55 L68 47 L56 48 L48 56 L36 57 Z"
          fill="#2563EB"
          stroke="#F8FAFC"
          strokeWidth="2.5"
          strokeLinejoin="round"
        />
        <polygon points="56,48 68,47 79,55 74,69 62,64" fill="#16A34A" stroke="#F8FAFC" strokeWidth="2" />
        <polygon points="43,47 50,45 48,51 42,51" fill="#22C55E" stroke="#F8FAFC" strokeWidth="1.6" />
      </svg>
    );
  }

  return (
    <img
      src={GECKGO_LOGO_SRC}
      alt="GeckGo browser gecko emblem"
      referrerPolicy="no-referrer"
      onError={() => setImgFailed(true)}
      className={`${SIZE_CLASSES[size]} object-cover shrink-0 border border-slate-300/60 dark:border-slate-700/80 ${className}`}
    />
  );
};
