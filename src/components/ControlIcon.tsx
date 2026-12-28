import {
  ArrowUpRight,
  Check,
  ChevronLeft,
  ChevronRight,
  Compass,
  Crosshair,
  Eye,
  Flame,
  Footprints,
  Hand,
  LogOut,
  Map,
  MapPin,
  Menu,
  MousePointer,
  Move,
  Shield,
  Skull,
  Sparkles,
  Sword,
  Swords,
  Target,
  Undo2,
  Volume2,
  Wind,
  Wrench,
  X,
  Zap,
  ZoomIn,
  ZoomOut,
  CloudFog,
  EyeOff,
} from 'lucide-react';
import { ControlIconId } from '../data/originsProfile';

export function ControlIcon({
  icon,
  className = 'h-4 w-4',
}: {
  icon: ControlIconId;
  className?: string;
}) {
  switch (icon) {
    case 'move':
      return <Move className={className} />;
    case 'camera':
      return <MousePointer className={className} />;
    case 'sword':
      return <Sword className={className} />;
    case 'heavy_sword':
      return <Swords className={className} />;
    case 'shield':
      return <Shield className={className} />;
    case 'crosshair':
      return <Crosshair className={className} />;
    case 'parkour':
      return <ArrowUpRight className={className} />;
    case 'interact':
      return <Hand className={className} />;
    case 'assassinate':
      return <Skull className={className} />;
    case 'sprint':
      return <Zap className={className} />;
    case 'crouch':
      return <EyeOff className={className} />;
    case 'tool':
      return <Wrench className={className} />;
    case 'smoke':
      return <CloudFog className={className} />;
    case 'map':
      return <Map className={className} />;
    case 'menu':
      return <Menu className={className} />;
    case 'mount':
      return <Footprints className={className} />;
    case 'whistle':
      return <Volume2 className={className} />;
    case 'eagle':
      return <Eye className={className} />;
    case 'dodge':
      return <Wind className={className} />;
    case 'lock_on':
      return <Target className={className} />;
    case 'special':
      return <Flame className={className} />;
    case 'compass':
      return <Compass className={className} />;
    case 'dismount':
      return <LogOut className={className} />;
    case 'confirm':
      return <Check className={className} />;
    case 'back':
      return <Undo2 className={className} />;
    case 'prev_tab':
      return <ChevronLeft className={className} />;
    case 'next_tab':
      return <ChevronRight className={className} />;
    case 'zoom_in':
      return <ZoomIn className={className} />;
    case 'zoom_out':
      return <ZoomOut className={className} />;
    case 'pin':
      return <MapPin className={className} />;
    case 'close':
      return <X className={className} />;
    case 'none':
    default:
      return <Sparkles className={className} />;
  }
}
