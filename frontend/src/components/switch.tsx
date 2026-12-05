// Adapted from shadcn/ui. MIT, Copyright (c) 2023 shadcn.
// Source pin, license and modifications: frontend/THIRD-PARTY-NOTICES.txt.
import type * as React from 'react';
import * as SwitchPrimitive from '@radix-ui/react-switch';

export function Switch({ className = '', ...props }: React.ComponentProps<typeof SwitchPrimitive.Root>) {
  return <SwitchPrimitive.Root data-slot="switch" className={`switch ${className}`} {...props}>
    <SwitchPrimitive.Thumb data-slot="switch-thumb" className="switch-thumb" />
  </SwitchPrimitive.Root>;
}
