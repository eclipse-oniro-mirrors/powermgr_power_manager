/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

import UIExtensionAbility from '@ohos.app.ability.UIExtensionAbility';

const TAG: string = 'ReverseChargeDialog';
const PAGE_PATH: string = 'pages/reverseChargeDialog';
const WINDOW_BG_COLOR: string = '#00000000';

/**
 * UIExtensionAbility entry of the reverse charge prompt dialog.
 * It is started by battery_manager through the sysDialog/power channel,
 * in the same way as PowerUiExtensionAbility.
 */
export default class ReverseChargeUiExtensionAbility extends UIExtensionAbility {
  onSessionCreate(want, session): void {
    AppStorage.setOrCreate('currentColorMode', this.context.config.colorMode);
    console.info(TAG, `onSessionCreate colorMode: ${this.context.config.colorMode}`);

    let storage: LocalStorage = new LocalStorage({
      'session': session,
      'context': this.context
    });

    session.loadContent(PAGE_PATH, storage);
    session.setWindowBackgroundColor(WINDOW_BG_COLOR);
    console.info(TAG, 'onSessionCreate loadContent success');
  }

  onForeground(): void {
    AppStorage.setOrCreate('currentColorMode', this.context.config.colorMode);
    console.info(TAG, `onForeground colorMode: ${this.context.config.colorMode}`);
  }

  onBackground(): void {
    console.info(TAG, 'onBackground');
  }

  onSessionDestroy(session): void {
    console.info(TAG, 'onSessionDestroy');
  }

  onDestroy(): void {
    console.info(TAG, 'onDestroy');
  }
}
