/*
 * LauncherJobTests.java
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package org.rstudio.studio.client.launcher.model;

import com.google.gwt.junit.client.GWTTestCase;

import junit.framework.Assert;

public class LauncherJobTests extends GWTTestCase
{
   @Override
   public String getModuleName()
   {
      return "org.rstudio.studio.RStudioTests";
   }
   
   public void testNullEnv()
   {
      LauncherJob job = new LauncherJob();
      
      Assert.assertEquals(null, job.environment);
   }
   
   public void testAddToNullEnv()
   {
      LauncherJob job = new LauncherJob();
      
      EnvironmentValue envValue = new EnvironmentValue();
      envValue.name = "HOME";
      envValue.value = "sweet home";
      
      job.setEnvironmentValue(envValue);
 
      Assert.assertNotNull(job.environment);
      Assert.assertEquals(1, job.environment.length);
      Assert.assertEquals("HOME", job.environment[0].name);
      Assert.assertEquals("sweet home", job.environment[0].value);
   }
   
   public void testUpdateExisting()
   {
      LauncherJob job = new LauncherJob();
      
      EnvironmentValue envValue = new EnvironmentValue();
      envValue.name = "HOME";
      envValue.value = "sweet home";
      
      job.setEnvironmentValue(envValue);
      
      EnvironmentValue newEnvValue = new EnvironmentValue();
      newEnvValue.name = "HOME";
      newEnvValue.value = "new sweet home";
      
      job.setEnvironmentValue(newEnvValue);
      
      Assert.assertNotNull(job.environment);
      Assert.assertEquals(1, job.environment.length);
      Assert.assertEquals("HOME", job.environment[0].name);
      Assert.assertEquals("new sweet home", job.environment[0].value);
   }
   
   public void testMultiple()
   {
      LauncherJob job = new LauncherJob();
   
      EnvironmentValue envValue1 = new EnvironmentValue();
      envValue1.name = "ONE";
      envValue1.value = "Value One";
      
      EnvironmentValue envValue2 = new EnvironmentValue();
      envValue2.name = "HOME";
      envValue2.value = "sweet home";
      
      EnvironmentValue envValue3 = new EnvironmentValue();
      envValue3.name = "THREE";
      envValue3.value = "Value Three";
      
      job.setEnvironmentValue(envValue1);
      job.setEnvironmentValue(envValue2);
      job.setEnvironmentValue(envValue3);
      
      Assert.assertNotNull(job.environment);
      Assert.assertEquals(3, job.environment.length);
   
      Assert.assertEquals("ONE", job.environment[0].name);
      Assert.assertEquals("Value One", job.environment[0].value);
   
      Assert.assertEquals("HOME", job.environment[1].name);
      Assert.assertEquals("sweet home", job.environment[1].value);
      
      Assert.assertEquals("THREE", job.environment[2].name);
      Assert.assertEquals("Value Three", job.environment[2].value);
   }
   
   public void testModifyOneOfMultiple()
   {
      LauncherJob job = new LauncherJob();
   
      EnvironmentValue envValue1 = new EnvironmentValue();
      envValue1.name = "ONE";
      envValue1.value = "Value One";
      
      EnvironmentValue envValue2 = new EnvironmentValue();
      envValue2.name = "HOME";
      envValue2.value = "sweet home";
      
      EnvironmentValue envValue3 = new EnvironmentValue();
      envValue3.name = "THREE";
      envValue3.value = "Value Three";
      
      job.setEnvironmentValue(envValue1);
      job.setEnvironmentValue(envValue2);
      job.setEnvironmentValue(envValue3);
      EnvironmentValue newEnvValue = new EnvironmentValue();
      newEnvValue.name = "HOME";
      newEnvValue.value = "new sweet home";
      
      job.setEnvironmentValue(newEnvValue);
      
      Assert.assertNotNull(job.environment);
      Assert.assertEquals(3, job.environment.length);
      Assert.assertEquals("HOME", job.environment[1].name);
      Assert.assertEquals("new sweet home", job.environment[1].value);
   }

}
