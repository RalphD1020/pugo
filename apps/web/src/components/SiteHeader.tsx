/**
 * Site masthead: the Pugo wordmark and primary navigation on a paper strip.
 * Quiet chrome, kept separate from the machine. Static (no request data) so
 * it renders identically in static exports.
 *
 * @see ../../../../docs/concepts/ux.md
 * @see ../../../../docs/concepts/web.md
 */

import Image from "next/image";
import Link from "next/link";
import { PlayCta } from "@/components/PlayCta";
import { SiteCopy, SiteMascot, SiteName, SitePath } from "@/content/site";

export function SiteHeader() {
  return (
    <header className="site-header">
      <Link href={SitePath.home} className="site-wordmark">
        <Image
          className="site-wordmark__mark"
          src={SiteMascot.src}
          width={SiteMascot.width}
          height={SiteMascot.height}
          alt=""
        />
        {SiteName}
      </Link>
      <nav className="site-nav" aria-label={SiteCopy.primaryNav}>
        <Link href={SitePath.howToPlay} className="site-nav__link">
          {SiteCopy.howToPlay}
        </Link>
        <Link href={SitePath.about} className="site-nav__link">
          {SiteCopy.about}
        </Link>
        <PlayCta variant="nav" />
      </nav>
    </header>
  );
}
