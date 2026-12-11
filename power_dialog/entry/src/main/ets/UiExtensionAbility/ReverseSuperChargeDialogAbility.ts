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
import UIExtensionContentSession from '@ohos.app.ability.UIExtensionContentSession';
import Want from '@ohos.app.ability.Want';
import commonEventManager from '@ohos.commonEventManager';

const TAG: string = 'RSCDialogAbility';
const BG_COLOR = '#00000000';
const CLOSE_EVENT = 'usual.event.battery.reverse_super_charge_dialog_close';

export default class ReverseSuperChargeDialogAbility extends UIExtensionAbility {
  private closeDialogSubscriber: commonEventManager.CommonEventSubscriber | null = null;

  onSessionCreate(want: Want, session: UIExtensionContentSession): void {
    console.log(TAG + ' onSessionCreate');
    if (!session) {
      console.error(TAG + ' invalid session');
      return;
    }
    try {
      AppStorage.setOrCreate('session', session);
      this.subscribeCloseDialogEvent(session);
      (session as UIExtensionContentSession)?.loadContent('pages/reverseSuperChargeDialog');
      (session as UIExtensionContentSession)?.setWindowBackgroundColor(BG_COLOR);
    } catch (error) {
      console.error(TAG + ' onSessionCreate error: ' + JSON.stringify(error));
      this.terminateSession(session as UIExtensionContentSession);
    }
  }

  private async terminateSession(session: UIExtensionContentSession): Promise<void> {
    try {
      await session.terminateSelf();
    } catch (err) {
      console.error(TAG + ' terminateSelf error: ' + JSON.stringify(err));
    }
  }

  private subscribeCloseDialogEvent(session: UIExtensionContentSession): void {
    this.unsubscribeCloseDialogEvent();
    try {
      const info: commonEventManager.CommonEventSubscribeInfo = {
        events: [CLOSE_EVENT],
        publisherPermission: 'ohos.permission.PUBLISH_SYSTEM_COMMON_EVENT'
      };
      this.closeDialogSubscriber = commonEventManager.createSubscriberSync(info);
      commonEventManager.subscribe(this.closeDialogSubscriber, (err, data) => {
        if (err) {
          console.error(TAG + ' subscribe close event failed: ' + JSON.stringify(err));
          return;
        }
        console.log(TAG + ' receive close event, terminate dialog');
        this.terminateSession(session);
      });
    } catch (err) {
      console.error(TAG + ' subscribe close event error: ' + JSON.stringify(err));
    }
  }

  private unsubscribeCloseDialogEvent(): void {
    const subscriber = this.closeDialogSubscriber;
    this.closeDialogSubscriber = null;
    if (subscriber === null) {
      return;
    }
    try {
      commonEventManager.unsubscribe(subscriber);
    } catch (err) {
      console.error(TAG + ' unsubscribe close event error: ' + JSON.stringify(err));
    }
  }

  onSessionDestroy(session: UIExtensionContentSession): void {
    console.log(TAG + ' onSessionDestroy');
    this.unsubscribeCloseDialogEvent();
    AppStorage.delete('session');
  }

  onDestroy(): void {
    console.log(TAG + ' onDestroy');
    this.unsubscribeCloseDialogEvent();
    AppStorage.delete('session');
  }
};
